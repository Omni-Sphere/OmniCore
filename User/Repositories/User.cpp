#include <OmniUtils/Hasher.hpp>
#include "User/Enums/PermissionMode.hpp"
#include "User/Repositories/User.hpp"
#include "Identity/Repositories/IdentityRepository.hpp"
#include <OmniData/QueryBuilder.hpp>
#include <functional>
#include <algorithm>
#include <sstream>

namespace omnisphere::repositories {

User::User(std::shared_ptr<omnisphere::data::DatabasePool> _database)
    : database(std::move(_database)) {}

bool User::Create(const omnisphere::dtos::CreateUser &user, const std::vector<std::string>& mutationFields) const {
  auto conn = database->Acquire();
  try {
    conn->BeginTransaction();

    auto insertData = omnisphere::types::BuildInsertQuery("\"Users\"", 0, user, mutationFields);

    auto pos = insertData.Query.find("\"Password\"");
    if (pos != std::string::npos && !user.Password.empty()) {
      size_t openParen = insertData.Query.find('(');
      size_t paramIdx = 0;
      for (size_t i = openParen + 1; i < pos; ++i) {
        if (insertData.Query[i] == ',') ++paramIdx;
      }
      if (paramIdx < insertData.Parameters.size()) {
        insertData.Parameters[paramIdx] = omnisphere::utils::Hasher::HashPassword(user.Password);
      }
    }

    if (!conn->RunPrepared(insertData.Query, insertData.Parameters)) {
      conn->RollbackTransaction();
      throw std::runtime_error("Error executing User::Create statement");
    }

    conn->CommitTransaction();
    return true;
  } catch (const std::exception &e) {
    conn->RollbackTransaction();
    throw std::runtime_error(std::string("[CreateUser Exception] ") + " " +
                             e.what());
  }
}

bool User::UpdateUserSequence() const {
  try {
    omnisphere::repositories::IdentityRepository identityRepo(database);
    identityRepo.GetNextCode("User", "USR");
    return true;
  } catch (const std::exception &e) {
    throw std::runtime_error(std::string("[UpdateUserSequence Exception] ") +
                             " " + e.what());
  }
}

int User::GetCurrentSequence() const {
  try {
    omnisphere::repositories::IdentityRepository identityRepo(database);
    auto dt = identityRepo.GetByDomain("User");
    if (dt.RowsCount() > 0) {
      return dt[0]["Sequence"].GetOptional<int>().value_or(1);
    }
    return 1;
  } catch (const std::exception &e) {
    throw std::runtime_error(std::string("[GetCurrentSequence Exception] ") +
                             " " + e.what());
  }
}

bool User::Update(const omnisphere::dtos::UpdateUser &user, const std::vector<std::string>& mutationFields) const {
  auto conn = database->Acquire();

  try 
  {
    auto updateColumns = omnisphere::types::ExtractUpdateColumns(user.Data, mutationFields);

    if(updateColumns.empty())
      return false;

    bool hasLastUpdatedBy = false;
    bool hasUpdateDate = false;
    for (const auto& c : updateColumns) {
      if (c.Column == "\"LastUpdatedBy\"") hasLastUpdatedBy = true;
      if (c.Column == "\"UpdateDate\"") hasUpdateDate = true;
    }
    if (!hasLastUpdatedBy) {
      updateColumns.push_back({"\"LastUpdatedBy\"", omnisphere::types::MakeSQLParam(user.Data.LastUpdatedBy.value_or("SYSTEM"))});
    }
    if (!hasUpdateDate) {
      auto now = std::chrono::system_clock::now();
      auto in_time_t = std::chrono::system_clock::to_time_t(now);
      char buf[32];
      std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", std::gmtime(&in_time_t));
      updateColumns.push_back({"\"UpdateDate\"", omnisphere::types::MakeSQLParam(user.Data.UpdateDate.value_or(std::string(buf)))});
    }
    
    auto updateResult = omnisphere::types::BuildUpdateQuery("\"Users\"", updateColumns, "\"Code\"", omnisphere::types::MakeSQLParam(user.Where.Code));

    if(!conn->RunPrepared(updateResult.Query, updateResult.Parameters))
      return false;
    
    return true;
  } 
  catch (const std::exception &e) 
  {
    conn->RollbackTransaction();
    throw std::runtime_error(std::string("[UpdateUser Exception]") + e.what());
  }
}

bool User::UpdatePassword(const omnisphere::enums::UserFilter &filter,
                          const std::string &value,
                          const std::string &oldPassword,
                          const std::string &newPassword,
                          std::optional<bool> changePasswordNextLogin) const {
  auto conn = database->Acquire();
  try {
    std::string sQuery = "UPDATE \"Users\" SET \"Password\" = ?, \"UpdateDate\" = CURRENT_TIMESTAMP";
    if (changePasswordNextLogin.has_value()) {
      sQuery += changePasswordNextLogin.value() ? ", \"ChangePasswordNextLogin\" = true" : ", \"ChangePasswordNextLogin\" = false";
    }
    sQuery += " WHERE ";

    const std::vector<uint8_t> hashedPassword =
        omnisphere::utils::Hasher::HashPassword(newPassword);

    std::vector<omnisphere::types::SQLParam> vParams = {
        omnisphere::types::MakeSQLParam(hashedPassword)};

    switch (filter) {
    case omnisphere::enums::UserFilter::Entry:
      sQuery += "\"Entry\" = ?";
      vParams.push_back(omnisphere::types::MakeSQLParam(std::stoi(value)));
      break;

    case omnisphere::enums::UserFilter::Code:
      sQuery += "\"Code\" = ?";
      vParams.push_back(omnisphere::types::MakeSQLParam(value));
      break;

    case omnisphere::enums::UserFilter::Email:
      sQuery += "\"Email\" = ?";
      vParams.push_back(omnisphere::types::MakeSQLParam(value));
      break;

    default:
      throw std::invalid_argument("Unsupported UserFilter in UpdatePassword");
    }

    conn->BeginTransaction();

    if (!conn->RunPrepared(sQuery, vParams))
      throw std::runtime_error("UpdatePassword failed");

    conn->CommitTransaction();

    return true;
  } catch (const std::exception &e) {
    conn->RollbackTransaction();
    throw std::runtime_error(std::string("[UpdatePassword Exception]: ") +
                             e.what());
  }
}

types::DataTable User::Read(const omnisphere::enums::UserFilter &filter,
                            const std::string &value,
                            const std::vector<std::string> &fields) const {
  auto conn = database->Acquire();
  try {
    auto selectFields = omnisphere::types::FilterModelFields<omnisphere::models::User>(fields);
    std::string filterCol;
    switch (filter) {
    case omnisphere::enums::UserFilter::Entry: filterCol = "\"Entry\""; break;
    case omnisphere::enums::UserFilter::Name: filterCol = "\"Name\""; break;
    case omnisphere::enums::UserFilter::Code: filterCol = "\"Code\""; break;
    case omnisphere::enums::UserFilter::Email: filterCol = "\"Email\""; break;
    case omnisphere::enums::UserFilter::Phone: filterCol = "\"Phone\""; break;
    case omnisphere::enums::UserFilter::Employee: filterCol = "\"Employee\""; break;
    default: filterCol = "\"Code\""; break;
    }

    std::vector<omnisphere::types::Condition> conditions = {
      {"", filterCol, "=", "?"},
      {"", "\"IsCanceled\"", "=", "?"}
    };
    auto qp = omnisphere::types::BuildQueryParts(selectFields, conditions);
    std::string sQuery = "SELECT " + qp.SelectClause + " FROM \"Users\" WHERE " + qp.WhereClause;

    std::vector<omnisphere::types::SQLParam> params = {
      omnisphere::types::MakeSQLParam(value),
      omnisphere::types::MakeSQLParam(false)
    };

    return conn->FetchPrepared(sQuery, params);
  } catch (const std::exception &e) {
    throw std::runtime_error(std::string("[ReadByUserFilter Exception] ") + e.what());
  }
}

types::DataTable User::Read(const omnisphere::dtos::SearchUsers &filter,
                            const std::vector<std::string> &fields) const {
  auto conn = database->Acquire();
  try {
    auto selectFields = omnisphere::types::FilterModelFields<omnisphere::models::User>(fields);
    std::vector<omnisphere::types::Condition> conditions = {
      {"", "\"IsCanceled\"", "=", "?"}
    };
    auto qp = omnisphere::types::BuildQueryParts(selectFields, conditions);
    std::string baseQuery = "SELECT " + qp.SelectClause + " FROM \"Users\" WHERE " + qp.WhereClause;

    return conn->FetchPrepared(baseQuery, { omnisphere::types::MakeSQLParam(false) });
  } catch (const std::exception &e) {
    throw std::runtime_error(std::string("ReadUsers exception: ") + e.what());
  }
}

omnisphere::types::DataTable User::GetByIds(const std::vector<int> &ids, const std::vector<std::string> &fields) const {
  if (ids.empty()) return omnisphere::types::DataTable{};
  auto conn = database->Acquire();
  auto selectFields = omnisphere::types::FilterModelFields<omnisphere::models::User>(fields);
  auto qp = omnisphere::types::BuildQueryParts(selectFields, {});
  std::string sQuery = "SELECT " + qp.SelectClause + " FROM \"Users\" WHERE \"IsCanceled\" = false AND \"Entry\" IN (";
  std::vector<omnisphere::types::SQLParam> params;
  for (size_t i = 0; i < ids.size(); ++i) {
    if (i > 0) sQuery += ", ";
    sQuery += "?";
    params.push_back(omnisphere::types::MakeSQLParam(ids[i]));
  }
  sQuery += ")";
  return conn->FetchPrepared(sQuery, params);
}

UserCursorPage User::GetPage(std::optional<int> afterEntry, int limit, const std::vector<std::string> &fields) const {
  auto conn = database->Acquire();
  std::string countQuery = "SELECT COALESCE(COUNT(*), 0) AS Total FROM \"Users\" WHERE \"IsCanceled\" = false";
  auto totalTable = conn->FetchResults(countQuery);
  int totalCount = 0;
  if (!totalTable.IsEmpty()) {
    const auto& row = totalTable[0];
    totalCount = row["Total"].GetOptional<int>().value_or(0);
  }

  auto selectFields = omnisphere::types::FilterModelFields<omnisphere::models::User>(fields);
  bool hasEntry = false;
  for (const auto& f : selectFields) {
    if (f == "\"Entry\"" || f == "Entry") { hasEntry = true; break; }
  }
  if (!hasEntry) {
    selectFields.insert(selectFields.begin(), "\"Entry\"");
  }

  std::vector<omnisphere::types::Condition> conditions = {
    {"", "\"IsCanceled\"", "=", "?"}
  };
  std::vector<omnisphere::types::SQLParam> params = {
    omnisphere::types::MakeSQLParam(false)
  };

  if (afterEntry.has_value()) {
    conditions.push_back({"", "\"Entry\"", ">", "?"});
    params.push_back(omnisphere::types::MakeSQLParam(afterEntry.value()));
  }

  auto qp = omnisphere::types::BuildQueryParts(selectFields, conditions);
  std::string sQuery = "SELECT " + qp.SelectClause + " FROM \"Users\" WHERE " + qp.WhereClause + " ORDER BY \"Entry\" ASC LIMIT ?";
  params.push_back(omnisphere::types::MakeSQLParam(limit + 1));

  auto table = conn->FetchPrepared(sQuery, params);
  UserCursorPage page;
  page.totalCount = totalCount;
  page.hasPreviousPage = afterEntry.has_value();

  size_t rowLimit = std::min<size_t>(table.RowsCount(), static_cast<size_t>(limit));
  for (size_t i = 0; i < rowLimit; ++i) {
    page.users.push_back(omnisphere::types::FromDataRow<omnisphere::models::User>(table[i]));
  }

  if (table.RowsCount() > static_cast<size_t>(limit)) {
    page.nextCursor = page.users.back().Entry;
  }

  return page;
}

bool User::ValidatePassword(const omnisphere::enums::UserFilter &searchFilter,
                            const std::string &filterValue,
                            const std::string &Password) const {
  auto conn = database->Acquire();
  try {
    std::string sQuery = "SELECT \"Password\" FROM \"Users\" WHERE ";

    switch (searchFilter) {
    case omnisphere::enums::UserFilter::Entry:
      sQuery += "\"Entry\" = ?";
      break;

    case omnisphere::enums::UserFilter::Code:
      sQuery += "\"Code\" = ?";
      break;

    case omnisphere::enums::UserFilter::Email:
      sQuery += "\"Email\" = ?";
      break;

    case omnisphere::enums::UserFilter::Phone:
      sQuery += "\"Phone\" = ?";
      break;

    default:
      break;
    }

    omnisphere::types::DataTable data =
        conn->FetchPrepared(sQuery, filterValue);

    if (data.IsEmpty())
      throw std::runtime_error("No records found");

    const auto& row = data[0];
    if (row["Password"].IsNull()) {
      return false;
    }

    std::vector<uint8_t> userPassword = row["Password"];
    if (userPassword.empty()) {
      return false;
    }

    if (omnisphere::utils::Hasher::VerifyPassword(Password, userPassword))
      return true;

    return false;
  } catch (const std::exception &e) {
    throw std::runtime_error(std::string("[ValidatePassword Exception]: ") +
                             e.what());
  }
}

bool User::ExistsEntry(const int &entry) const {
  auto conn = database->Acquire();
  try {
    const std::string sQuery =
        "SELECT COALESCE(COUNT(*), 0) AS \"Total\" FROM \"Users\" WHERE \"Entry\" = ?";

    omnisphere::types::DataTable data =
        conn->FetchPrepared(sQuery, std::to_string(entry));

    if (data.IsEmpty())
      return false;

    const auto& row = data[0];
    int total = row["Total"].GetOptional<int>().value_or(0);
    return total > 0;
  } catch (const std::exception &e) {
    throw std::runtime_error(e.what());
  }
}

bool User::ExistsCode(const std::string &code) const {
  auto conn = database->Acquire();
  try {
    const std::string sQuery =
        "SELECT COALESCE(COUNT(*), 0) AS \"Total\" FROM \"Users\" WHERE \"Code\" = ?";

    omnisphere::types::DataTable data = conn->FetchPrepared(sQuery, code);

    if (data.IsEmpty())
      return false;

    const auto& row = data[0];
    int total = row["Total"].GetOptional<int>().value_or(0);
    return total > 0;
  } catch (const std::exception &e) {
    throw std::runtime_error(e.what());
  }
}

bool User::Delete(const std::string &code) const {
  auto conn = database->Acquire();
  try {
    std::string sql = "UPDATE \"Users\" SET \"IsCanceled\" = true, \"IsActive\" = false, \"UpdateDate\" = CURRENT_TIMESTAMP WHERE \"Code\" = ?";
    return conn->RunPrepared(sql, { omnisphere::types::MakeSQLParam(code) });
  } catch (const std::exception &e) {
    throw std::runtime_error(std::string("[User Delete Exception] ") + e.what());
  }
}

bool User::HasSuperUser() const {
  try {
    auto db = database->Acquire();
    auto dt = db->FetchPrepared(
        R"(SELECT 1 FROM "Users" WHERE "SuperUser" = TRUE LIMIT 1)",
        std::vector<omnisphere::types::SQLParam>{},
        "User::HasSuperUser");
    return dt.RowsCount() > 0;
  } catch (const std::exception &e) {
    throw std::runtime_error(std::string("[HasSuperUser Exception] ") + e.what());
  }
}

} // namespace omnisphere::repositories
