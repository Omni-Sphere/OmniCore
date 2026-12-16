#include "Notification/NotificationTemplateService.hpp"
#include <OmniCore/Authorization/AuthGuard.hpp>
#include <boost/json.hpp>
#include <sstream>
#include <iomanip>
#include <cctype>

namespace omnisphere::services
{
    NotificationTemplateService::NotificationTemplateService(
        std::shared_ptr<omnisphere::repositories::NotificationTemplateRepository> repo,
        std::shared_ptr<omnisphere::services::Authorization> authService)
        : m_repo(std::move(repo)), m_authService(std::move(authService))
    {
    }

    NotificationTemplateService::NotificationTemplateService(
        std::shared_ptr<omnisphere::data::DatabasePool> dbPool,
        std::shared_ptr<omnisphere::services::Authorization> authService)
        : m_repo(std::make_shared<omnisphere::repositories::NotificationTemplateRepository>(std::move(dbPool))),
          m_authService(std::move(authService))
    {
    }

    std::vector<omnisphere::models::NotificationTemplate> NotificationTemplateService::GetAll(
        const omnisphere::models::SecurityContext& ctx,
        const std::optional<std::string>& typeCode,
        const std::optional<std::string>& channel) const
    {
        if (m_authService)
        {
            omnisphere::authorization::RequirePermission(m_authService, ctx, "MOD_NOTIFICATIONS", "CORE_NOTIF_CONFIG");
        }
        if (!m_repo) return {};
        return m_repo->GetAll(typeCode, channel);
    }

    std::optional<omnisphere::models::NotificationTemplate> NotificationTemplateService::GetByCode(
        const omnisphere::models::SecurityContext& ctx,
        const std::string& code) const
    {
        if (m_authService)
        {
            omnisphere::authorization::RequirePermission(m_authService, ctx, "MOD_NOTIFICATIONS", "CORE_NOTIF_CONFIG");
        }
        if (!m_repo) return std::nullopt;
        return m_repo->GetByCode(code);
    }

    std::optional<omnisphere::models::NotificationTemplate> NotificationTemplateService::GetActiveByTypeCode(
        const std::string& typeCode,
        const std::string& channel,
        const std::string& locale) const
    {
        if (!m_repo) return std::nullopt;
        return m_repo->GetActiveByTypeCode(typeCode, channel, locale);
    }

    std::optional<omnisphere::models::NotificationTemplate> NotificationTemplateService::Save(
        const omnisphere::models::SecurityContext& ctx,
        const omnisphere::dtos::SaveNotificationTemplateInput& input) const
    {
        if (m_authService)
        {
            omnisphere::authorization::RequirePermission(m_authService, ctx, "MOD_NOTIFICATIONS", "CORE_NOTIF_CONFIG");
        }
        if (!m_repo) return std::nullopt;

        auto dto = input;
        if (!dto.userCode.has_value() || dto.userCode->empty())
        {
            dto.userCode = ctx.userCode.empty() ? "SYSTEM" : ctx.userCode;
        }
        return m_repo->Save(dto);
    }

    bool NotificationTemplateService::Delete(
        const omnisphere::models::SecurityContext& ctx,
        const std::string& code) const
    {
        if (m_authService)
        {
            omnisphere::authorization::RequirePermission(m_authService, ctx, "MOD_NOTIFICATIONS", "CORE_NOTIF_CONFIG");
        }
        if (!m_repo) return false;
        return m_repo->Delete(code);
    }

    std::string NotificationTemplateService::RenderTemplate(const std::string& tmpl, const std::string& metadataJson)
    {
        if (tmpl.empty() || metadataJson.empty()) return tmpl;

        boost::system::error_code ec;
        auto parsed = boost::json::parse(metadataJson, ec);
        if (ec || !parsed.is_object()) return tmpl;

        const auto& obj = parsed.as_object();
        std::string result = tmpl;

        auto toUpperSnake = [](const std::string& key) {
            std::string out;
            out.reserve(key.size() + 4);
            for (size_t i = 0; i < key.size(); ++i)
            {
                unsigned char c = static_cast<unsigned char>(key[i]);
                if (std::isupper(c) && i > 0 && !std::isupper(static_cast<unsigned char>(key[i - 1])) && key[i - 1] != '_')
                {
                    out.push_back('_');
                }
                out.push_back(static_cast<char>(std::toupper(c)));
            }
            return out;
        };

        auto replaceAll = [&](const std::string& placeholder, const std::string& replacement) {
            size_t pos = 0;
            while ((pos = result.find(placeholder, pos)) != std::string::npos)
            {
                result.replace(pos, placeholder.length(), replacement);
                pos += replacement.length();
            }
        };

        for (const auto& kv : obj)
        {
            std::string keyStr(kv.key());
            std::string replacement;
            if (kv.value().is_string())
            {
                replacement = std::string(kv.value().as_string());
            }
            else if (kv.value().is_int64())
            {
                replacement = std::to_string(kv.value().as_int64());
            }
            else if (kv.value().is_uint64())
            {
                replacement = std::to_string(kv.value().as_uint64());
            }
            else if (kv.value().is_double())
            {
                std::ostringstream oss;
                oss << std::fixed << std::setprecision(2) << kv.value().as_double();
                replacement = oss.str();
            }
            else if (kv.value().is_bool())
            {
                replacement = kv.value().as_bool() ? "true" : "false";
            }

            replaceAll("{" + toUpperSnake(keyStr) + "}", replacement);
            replaceAll("{" + keyStr + "}", replacement);
            replaceAll("{{" + keyStr + "}}", replacement);
        }
        return result;
    }
} // namespace omnisphere::services

