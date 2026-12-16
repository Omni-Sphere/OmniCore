#pragma once
#include <OmniData/DatabasePool.hpp>
#include "Notification/Models/NotificationTemplate.hpp"
#include "Notification/DTOs/SaveNotificationTemplateInput.hpp"
#include <memory>
#include <vector>
#include <optional>
#include <string>

namespace omnisphere::repositories
{
    class NotificationTemplateRepository
    {
    public:
        explicit NotificationTemplateRepository(std::shared_ptr<omnisphere::data::DatabasePool> dbPool);

        std::vector<omnisphere::models::NotificationTemplate> GetAll(
            const std::optional<std::string>& typeCode = std::nullopt,
            const std::optional<std::string>& channel = std::nullopt) const;

        std::optional<omnisphere::models::NotificationTemplate> GetByCode(const std::string& code) const;

        std::optional<omnisphere::models::NotificationTemplate> GetActiveByTypeCode(
            const std::string& typeCode,
            const std::string& channel = "IN_APP",
            const std::string& locale = "es") const;

        std::optional<omnisphere::models::NotificationTemplate> Save(
            const omnisphere::dtos::SaveNotificationTemplateInput& input) const;

        bool Delete(const std::string& code) const;

    private:
        std::shared_ptr<omnisphere::data::DatabasePool> m_dbPool;
    };
} // namespace omnisphere::repositories

