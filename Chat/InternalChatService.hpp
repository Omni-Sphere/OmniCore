#pragma once
#include <OmniData/DatabasePool.hpp>
#include <OmniCore/Authorization/Authorization.hpp>
#include <OmniCore/Authorization/Models/SecurityContext.hpp>
#include "Notification/SystemNotificationService.hpp"
#include "Chat/Repositories/InternalChatRepository.hpp"
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace omnisphere::services
{
    class InternalChatService
    {
    public:
        explicit InternalChatService(
            std::shared_ptr<omnisphere::data::DatabasePool> dbPool,
            std::shared_ptr<omnisphere::services::Authorization> authService = nullptr,
            std::shared_ptr<omnisphere::services::SystemNotificationService> notifService = nullptr);

        std::vector<omnisphere::models::InternalChatDirectoryUser> GetDirectoryUsers(
            const omnisphere::models::SecurityContext& ctx) const;

        std::vector<omnisphere::models::InternalConversation> GetMyConversations(
            const omnisphere::models::SecurityContext& ctx) const;

        std::optional<omnisphere::models::InternalConversation> OpenDirectConversation(
            const omnisphere::models::SecurityContext& ctx,
            const std::string& targetUserCode) const;

        std::optional<omnisphere::models::InternalConversation> CreateGroupConversation(
            const omnisphere::models::SecurityContext& ctx,
            const omnisphere::dtos::CreateInternalGroupInput& input) const;

        std::vector<omnisphere::models::InternalMessage> GetMessages(
            const omnisphere::models::SecurityContext& ctx,
            int conversationEntry,
            int limit = 60,
            std::optional<int> beforeEntry = std::nullopt) const;

        std::optional<omnisphere::models::InternalMessage> SendMessage(
            const omnisphere::models::SecurityContext& ctx,
            const omnisphere::dtos::SendInternalMessageInput& input) const;

        bool MarkConversationRead(
            const omnisphere::models::SecurityContext& ctx,
            int conversationEntry) const;

    private:
        std::shared_ptr<omnisphere::repositories::InternalChatRepository> m_repo;
        std::shared_ptr<omnisphere::services::Authorization> m_authService;
        std::shared_ptr<omnisphere::services::SystemNotificationService> m_notifService;
    };
} // namespace omnisphere::services

