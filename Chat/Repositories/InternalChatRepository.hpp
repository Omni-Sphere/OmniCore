#pragma once
#include <OmniData/DatabasePool.hpp>
#include "Chat/Models/InternalConversation.hpp"
#include "Chat/Models/InternalMessage.hpp"
#include "Chat/DTOs/SendInternalMessageInput.hpp"
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace omnisphere::repositories
{
    class InternalChatRepository
    {
    public:
        explicit InternalChatRepository(std::shared_ptr<omnisphere::data::DatabasePool> dbPool);

        std::vector<omnisphere::models::InternalChatDirectoryUser> GetDirectoryUsers(const std::string& excludeUserCode) const;
        std::string GetUserDisplayName(const std::string& userCode) const;

        std::vector<omnisphere::models::InternalConversation> GetUserConversations(const std::string& userCode) const;
        std::optional<omnisphere::models::InternalConversation> GetConversationForUser(int conversationEntry, const std::string& userCode) const;
        std::vector<omnisphere::models::InternalParticipant> GetParticipants(int conversationEntry) const;
        bool IsActiveParticipant(int conversationEntry, const std::string& userCode) const;

        std::optional<omnisphere::models::InternalConversation> GetOrCreateDirectConversation(
            const std::string& currentUserCode,
            const std::string& targetUserCode) const;

        std::optional<omnisphere::models::InternalConversation> CreateGroupConversation(
            const std::string& creatorUserCode,
            const std::string& name,
            const std::vector<std::string>& memberCodes) const;

        std::vector<omnisphere::models::InternalMessage> GetMessages(
            int conversationEntry,
            const std::string& viewerUserCode,
            int limit = 60,
            std::optional<int> beforeEntry = std::nullopt) const;

        std::optional<omnisphere::models::InternalMessage> CreateMessage(
            const std::string& senderUserCode,
            const omnisphere::dtos::SendInternalMessageInput& input) const;

        int MarkConversationRead(int conversationEntry, const std::string& userCode) const;

    private:
        std::shared_ptr<omnisphere::data::DatabasePool> m_dbPool;
    };
} // namespace omnisphere::repositories

