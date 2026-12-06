#include "Currency/Repositories/Currency.hpp"
#include "Currency/Models/Currency.hpp"
#include <OmniData/QueryBuilder.hpp>
#include <OmniData/SQLParams.hpp>
#include <chrono>
#include <iostream>

namespace omnisphere::repositories {

Currency::Currency(std::shared_ptr<omnisphere::data::DatabasePool> dbPool)
    : m_dbPool(std::move(dbPool)) {}

Currency::~Currency() = default;

bool Currency::Create(const omnisphere::dtos::CreateCurrency& dto) const {
  try {
    if (!m_dbPool) return false;
    auto insertData = omnisphere::types::BuildInsertQuery("\"Currencies\"", 0, dto);
    auto conn = m_dbPool->Acquire();
    return conn->RunPrepared(insertData.Query, insertData.Parameters);
  } catch (const std::exception& e) {
    std::cerr << "[CurrencyRepository::Create Exception] " << e.what() << std::endl;
    return false;
  }
}

bool Currency::Update(const omnisphere::dtos::UpdateCurrency& dto, const std::vector<std::string>& mutationFields) const {
  try {
    if (!m_dbPool || dto.Entry <= 0) return false;
    auto mutableDto = dto;
    auto updateCols = omnisphere::types::ExtractUpdateColumns(mutableDto, mutationFields);

    bool hasUpdateDate = false;
    for (const auto& c : updateCols) {
      if (c.Column == "\"UpdateDate\"") {
        hasUpdateDate = true;
        break;
      }
    }
    if (!hasUpdateDate) {
      auto now = std::chrono::system_clock::now();
      auto in_time_t = std::chrono::system_clock::to_time_t(now);
      char buf[32];
      std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", std::gmtime(&in_time_t));
      updateCols.push_back({"\"UpdateDate\"", omnisphere::types::MakeSQLParam(std::string(buf))});
    }

    auto updateResult = omnisphere::types::BuildUpdateQuery(
      "\"Currencies\"", updateCols, "\"Entry\"", omnisphere::types::MakeSQLParam(dto.Entry)
    );
    auto conn = m_dbPool->Acquire();
    return conn->RunPrepared(updateResult.Query, updateResult.Parameters);
  } catch (const std::exception& e) {
    std::cerr << "[CurrencyRepository::Update Exception] " << e.what() << std::endl;
    return false;
  }
}

omnisphere::types::DataTable
Currency::Read(const omnisphere::dtos::GetCurrency& filter, const std::vector<std::string>& fields) const {
  try {
    if (!m_dbPool) return {};
    auto selectFields = omnisphere::types::FilterModelFields<omnisphere::models::Currency>(fields);
    std::vector<omnisphere::types::Condition> conditions;
    std::vector<omnisphere::types::SQLParam> params;

    if (filter.Entry.has_value() && *filter.Entry > 0) {
      conditions.push_back({"", "\"Entry\"", "=", "?"});
      params.push_back(omnisphere::types::MakeSQLParam(*filter.Entry));
    } else if (filter.Code.has_value() && !filter.Code->empty()) {
      conditions.push_back({"", "\"Code\"", "=", "?"});
      params.push_back(omnisphere::types::MakeSQLParam(*filter.Code));
    }

    auto qp = omnisphere::types::BuildQueryParts(selectFields, conditions);
    std::string sQuery = "SELECT " + qp.SelectClause + " FROM \"Currencies\"";
    if (!qp.WhereClause.empty()) {
      sQuery += " WHERE " + qp.WhereClause;
    }
    sQuery += " LIMIT 1";

    auto conn = m_dbPool->Acquire();
    return conn->FetchPrepared(sQuery, params);
  } catch (const std::exception& e) {
    std::cerr << "[CurrencyRepository::Read Exception] " << e.what() << std::endl;
    return {};
  }
}

omnisphere::types::DataTable
Currency::ReadAll(bool onlyActive, const std::vector<std::string>& fields) const {
  try {
    if (!m_dbPool) return {};
    auto selectFields = omnisphere::types::FilterModelFields<omnisphere::models::Currency>(fields);
    std::vector<omnisphere::types::Condition> conditions;
    std::vector<omnisphere::types::SQLParam> params;

    if (onlyActive) {
      conditions.push_back({"", "\"IsActive\"", "=", "?"});
      params.push_back(omnisphere::types::MakeSQLParam(true));
    }

    auto qp = omnisphere::types::BuildQueryParts(selectFields, conditions);
    std::string sQuery = "SELECT " + qp.SelectClause + " FROM \"Currencies\"";
    if (!qp.WhereClause.empty()) {
      sQuery += " WHERE " + qp.WhereClause;
    }
    sQuery += " ORDER BY \"Entry\" ASC";

    auto conn = m_dbPool->Acquire();
    return conn->FetchPrepared(sQuery, params);
  } catch (const std::exception& e) {
    std::cerr << "[CurrencyRepository::ReadAll Exception] " << e.what() << std::endl;
    return {};
  }
}

} // namespace omnisphere::repositories

