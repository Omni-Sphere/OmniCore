#include "Notification/Repositories/NotificationTemplateRepository.hpp"
#include <OmniData/DataMapper.hpp>
#include <iostream>

namespace omnisphere::repositories
{
    NotificationTemplateRepository::NotificationTemplateRepository(std::shared_ptr<omnisphere::data::DatabasePool> dbPool)
        : m_dbPool(std::move(dbPool))
    {
    }

    std::vector<omnisphere::models::NotificationTemplate> NotificationTemplateRepository::GetAll(
        const std::optional<std::string>& typeCode,
        const std::optional<std::string>& channel) const
    {
        if (!m_dbPool) return {};
        try
        {
            auto conn = m_dbPool->Acquire();
            std::string sql = R"(
                SELECT "Entry", "Code", "TypeCode", "Channel", "Locale",
                       "TitleTemplate", "MessageTemplate", "VariablesJson",
                       "IsActive", "CreatedBy", "CreateDate", "LastUpdatedBy", "UpdateDate"
                FROM "NotificationTemplates"
                WHERE 1=1
            )";
            std::vector<omnisphere::types::SQLParam> params;

            if (typeCode.has_value() && !typeCode->empty())
            {
                sql += " AND \"TypeCode\" = ? ";
                params.push_back(omnisphere::types::MakeSQLParam(*typeCode));
            }
            if (channel.has_value() && !channel->empty())
            {
                sql += " AND \"Channel\" = ? ";
                params.push_back(omnisphere::types::MakeSQLParam(*channel));
            }

            sql += " ORDER BY \"TypeCode\" ASC, \"Channel\" ASC, \"Locale\" ASC ";

            auto dt = params.empty()
                ? conn->FetchResults(sql)
                : conn->FetchPrepared(sql, params);

            return omnisphere::types::DataTableToModels<omnisphere::models::NotificationTemplate>(dt);
        }
        catch (const std::exception& ex)
        {
            std::cerr << "[NotificationTemplateRepository::GetAll Exception] " << ex.what() << std::endl;
            return {};
        }
    }

    std::optional<omnisphere::models::NotificationTemplate> NotificationTemplateRepository::GetByCode(const std::string& code) const
    {
        if (!m_dbPool || code.empty()) return std::nullopt;
        try
        {
            auto conn = m_dbPool->Acquire();
            std::string sql = R"(
                SELECT "Entry", "Code", "TypeCode", "Channel", "Locale",
                       "TitleTemplate", "MessageTemplate", "VariablesJson",
                       "IsActive", "CreatedBy", "CreateDate", "LastUpdatedBy", "UpdateDate"
                FROM "NotificationTemplates"
                WHERE "Code" = ?
                LIMIT 1
            )";
            auto dt = conn->FetchPrepared(sql, { omnisphere::types::MakeSQLParam(code) });
            if (!dt.IsEmpty())
            {
                return omnisphere::types::FromDataRow<omnisphere::models::NotificationTemplate>(dt[0]);
            }
            return std::nullopt;
        }
        catch (const std::exception& ex)
        {
            std::cerr << "[NotificationTemplateRepository::GetByCode Exception] " << ex.what() << std::endl;
            return std::nullopt;
        }
    }

    std::optional<omnisphere::models::NotificationTemplate> NotificationTemplateRepository::GetActiveByTypeCode(
        const std::string& typeCode,
        const std::string& channel,
        const std::string& locale) const
    {
        if (!m_dbPool || typeCode.empty()) return std::nullopt;
        try
        {
            auto conn = m_dbPool->Acquire();
            std::string sql = R"(
                SELECT "Entry", "Code", "TypeCode", "Channel", "Locale",
                       "TitleTemplate", "MessageTemplate", "VariablesJson",
                       "IsActive", "CreatedBy", "CreateDate", "LastUpdatedBy", "UpdateDate"
                FROM "NotificationTemplates"
                WHERE "TypeCode" = ? AND "Channel" = ? AND "Locale" = ? AND "IsActive" = true
                LIMIT 1
            )";
            auto dt = conn->FetchPrepared(sql, {
                omnisphere::types::MakeSQLParam(typeCode),
                omnisphere::types::MakeSQLParam(channel.empty() ? "IN_APP" : channel),
                omnisphere::types::MakeSQLParam(locale.empty() ? "es" : locale)
            });
            if (!dt.IsEmpty())
            {
                return omnisphere::types::FromDataRow<omnisphere::models::NotificationTemplate>(dt[0]);
            }
            return std::nullopt;
        }
        catch (const std::exception& ex)
        {
            std::cerr << "[NotificationTemplateRepository::GetActiveByTypeCode Exception] " << ex.what() << std::endl;
            return std::nullopt;
        }
    }

    std::optional<omnisphere::models::NotificationTemplate> NotificationTemplateRepository::Save(
        const omnisphere::dtos::SaveNotificationTemplateInput& input) const
    {
        if (!m_dbPool || input.code.empty() || input.typeCode.empty()) return std::nullopt;
        try
        {
            auto conn = m_dbPool->Acquire();
            std::string channel = (input.channel.has_value() && !input.channel->empty()) ? *input.channel : "IN_APP";
            std::string locale = (input.locale.has_value() && !input.locale->empty()) ? *input.locale : "es";
            std::string vars = input.variablesJson.value_or("[]");
            bool isActive = input.isActive.value_or(true);
            std::string user = (input.userCode.has_value() && !input.userCode->empty()) ? *input.userCode : "SYSTEM";

            std::string sql = R"(
                INSERT INTO "NotificationTemplates"
                    ("Code", "TypeCode", "Channel", "Locale", "TitleTemplate", "MessageTemplate",
                     "VariablesJson", "IsActive", "CreatedBy", "CreateDate", "LastUpdatedBy", "UpdateDate")
                VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, CURRENT_TIMESTAMP, ?, CURRENT_TIMESTAMP)
                ON CONFLICT ("Code") DO UPDATE SET
                    "TypeCode" = EXCLUDED."TypeCode",
                    "Channel" = EXCLUDED."Channel",
                    "Locale" = EXCLUDED."Locale",
                    "TitleTemplate" = EXCLUDED."TitleTemplate",
                    "MessageTemplate" = EXCLUDED."MessageTemplate",
                    "VariablesJson" = EXCLUDED."VariablesJson",
                    "IsActive" = EXCLUDED."IsActive",
                    "LastUpdatedBy" = EXCLUDED."LastUpdatedBy",
                    "UpdateDate" = CURRENT_TIMESTAMP
            )";

            bool ok = conn->RunPrepared(sql, {
                omnisphere::types::MakeSQLParam(input.code),
                omnisphere::types::MakeSQLParam(input.typeCode),
                omnisphere::types::MakeSQLParam(channel),
                omnisphere::types::MakeSQLParam(locale),
                omnisphere::types::MakeSQLParam(input.titleTemplate),
                omnisphere::types::MakeSQLParam(input.messageTemplate),
                omnisphere::types::MakeSQLParam(vars),
                omnisphere::types::MakeSQLParam(isActive),
                omnisphere::types::MakeSQLParam(user),
                omnisphere::types::MakeSQLParam(user)
            });

            if (!ok) return std::nullopt;
            return GetByCode(input.code);
        }
        catch (const std::exception& ex)
        {
            std::cerr << "[NotificationTemplateRepository::Save Exception] " << ex.what() << std::endl;
            return std::nullopt;
        }
    }

    bool NotificationTemplateRepository::Delete(const std::string& code) const
    {
        if (!m_dbPool || code.empty()) return false;
        try
        {
            auto conn = m_dbPool->Acquire();
            std::string sql = R"(DELETE FROM "NotificationTemplates" WHERE "Code" = ?)";
            return conn->RunPrepared(sql, { omnisphere::types::MakeSQLParam(code) });
        }
        catch (const std::exception& ex)
        {
            std::cerr << "[NotificationTemplateRepository::Delete Exception] " << ex.what() << std::endl;
            return false;
        }
    }
} // namespace omnisphere::repositories

