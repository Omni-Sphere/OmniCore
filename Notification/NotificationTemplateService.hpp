#pragma once
#include <OmniData/DatabasePool.hpp>
#include <OmniCore/Authorization/Authorization.hpp>
#include <OmniCore/Authorization/Models/SecurityContext.hpp>
#include "Notification/Repositories/NotificationTemplateRepository.hpp"
#include "Notification/Models/NotificationTemplate.hpp"
#include "Notification/DTOs/SaveNotificationTemplateInput.hpp"
#include <memory>
#include <vector>
#include <optional>
#include <string>

namespace omnisphere::services
{
    class NotificationTemplateService
    {
    public:
        explicit NotificationTemplateService(
            std::shared_ptr<omnisphere::repositories::NotificationTemplateRepository> repo,
            std::shared_ptr<omnisphere::services::Authorization> authService = nullptr);

        explicit NotificationTemplateService(
            std::shared_ptr<omnisphere::data::DatabasePool> dbPool,
            std::shared_ptr<omnisphere::services::Authorization> authService = nullptr);

        std::vector<omnisphere::models::NotificationTemplate> GetAll(
            const omnisphere::models::SecurityContext& ctx,
            const std::optional<std::string>& typeCode = std::nullopt,
            const std::optional<std::string>& channel = std::nullopt) const;

        std::optional<omnisphere::models::NotificationTemplate> GetByCode(
            const omnisphere::models::SecurityContext& ctx,
            const std::string& code) const;

        std::optional<omnisphere::models::NotificationTemplate> GetActiveByTypeCode(
            const std::string& typeCode,
            const std::string& channel = "IN_APP",
            const std::string& locale = "es") const;

        std::optional<omnisphere::models::NotificationTemplate> Save(
            const omnisphere::models::SecurityContext& ctx,
            const omnisphere::dtos::SaveNotificationTemplateInput& input) const;

        bool Delete(
            const omnisphere::models::SecurityContext& ctx,
            const std::string& code) const;

        // Interpola placeholders {{variable}} usando los campos de metadataJson
        static std::string RenderTemplate(const std::string& tmpl, const std::string& metadataJson);

    private:
        std::shared_ptr<omnisphere::repositories::NotificationTemplateRepository> m_repo;
        std::shared_ptr<omnisphere::services::Authorization> m_authService;
    };
} // namespace omnisphere::services

