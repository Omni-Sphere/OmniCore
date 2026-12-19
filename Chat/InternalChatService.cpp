#include "Chat/InternalChatService.hpp"
#include "License/Services/LicenseService.hpp"
#include "License/Models/LicenseModules.hpp"
#include <OmniCore/Authorization/AuthGuard.hpp>
#include <OmniUtils/Http/SubscriptionBroker.hpp>
#include <boost/json.hpp>
#include <iostream>
#include <stdexcept>

namespace omnisphere::services
{
    namespace
    {
        void RequireInternalChatLicense()
        {
            auto lic = omnisphere::services::LicenseService::GetSharedInstance();
            if (!lic || !lic->IsModuleLicensed(omnisphere::license::MODULE_INTERNAL_CHAT))
            {
                throw omnisphere::services::LicenseException(
                    "Acceso denegado: El módulo 'MODULE_INTERNAL_CHAT' no está incluido en la licencia activa.");
            }
        }

        void EnrichConversationPresence(omnisphere::models::InternalConversation& conv)
        {
            auto& broker = omnisphere::net::SubscriptionBroker::Instance();
            if (conv.peerUserCode.has_value() && !conv.peerUserCode->empty())
            {
                conv.peerIsOnline = broker.IsUserOnline(*conv.peerUserCode);
            }
            for (auto& part : conv.participants)
            {
                part.isOnline = broker.IsUserOnline(part.userCode);
            }
        }

        boost::json::object SerializeMessagePayload(const omnisphere::models::InternalMessage& msg)
        {
            boost::json::object m;
            m["Entry"] = msg.entry;
            m["Code"] = msg.code;
            m["ConversationEntry"] = msg.conversationEntry;
            m["SenderUserCode"] = msg.senderUserCode;
            m["SenderUserName"] = msg.senderUserName;
            m["MessageType"] = msg.messageType;
            m["Content"] = msg.content;
            m["MediaUrl"] = msg.mediaUrl.has_value() ? boost::json::value(*msg.mediaUrl) : boost::json::value(nullptr);
            m["MediaFileName"] = msg.mediaFileName.has_value() ? boost::json::value(*msg.mediaFileName) : boost::json::value(nullptr);
            m["ReplyToMessageEntry"] = msg.replyToMessageEntry.has_value() ? boost::json::value(*msg.replyToMessageEntry) : boost::json::value(nullptr);
            m["IsEdited"] = msg.isEdited;
            m["IsDeleted"] = msg.isDeleted;
            m["IsReadByPeer"] = msg.isReadByPeer;
            m["CreateDate"] = msg.createDate.value_or("");
            return m;
        }
    }

    InternalChatService::InternalChatService(
        std::shared_ptr<omnisphere::data::DatabasePool> dbPool,
        std::shared_ptr<omnisphere::services::Authorization> authService,
        std::shared_ptr<omnisphere::services::SystemNotificationService> notifService)
        : m_repo(std::make_shared<omnisphere::repositories::InternalChatRepository>(std::move(dbPool))),
          m_authService(std::move(authService)),
          m_notifService(std::move(notifService))
    {
    }

    std::vector<omnisphere::models::InternalChatDirectoryUser> InternalChatService::GetDirectoryUsers(
        const omnisphere::models::SecurityContext& ctx) const
    {
        RequireInternalChatLicense();
        AUTHORIZE(ctx, "MOD_INTERNAL_CHAT", "CORE_CHAT_VIEW");
        if (!m_repo || ctx.userCode.empty()) return {};

        auto users = m_repo->GetDirectoryUsers(ctx.userCode);
        auto& broker = omnisphere::net::SubscriptionBroker::Instance();
        for (auto& u : users)
        {
            u.isOnline = broker.IsUserOnline(u.code);
        }
        return users;
    }

    std::vector<omnisphere::models::InternalConversation> InternalChatService::GetMyConversations(
        const omnisphere::models::SecurityContext& ctx) const
    {
        RequireInternalChatLicense();
        AUTHORIZE(ctx, "MOD_INTERNAL_CHAT", "CORE_CHAT_VIEW");
        if (!m_repo || ctx.userCode.empty()) return {};

        auto convs = m_repo->GetUserConversations(ctx.userCode);
        for (auto& c : convs)
        {
            EnrichConversationPresence(c);
        }
        return convs;
    }

    std::optional<omnisphere::models::InternalConversation> InternalChatService::OpenDirectConversation(
        const omnisphere::models::SecurityContext& ctx,
        const std::string& targetUserCode) const
    {
        RequireInternalChatLicense();
        AUTHORIZE(ctx, "MOD_INTERNAL_CHAT", "CORE_CHAT_SEND");
        if (!m_repo || ctx.userCode.empty() || targetUserCode.empty()) return std::nullopt;

        auto convOpt = m_repo->GetOrCreateDirectConversation(ctx.userCode, targetUserCode);
        if (convOpt.has_value())
        {
            EnrichConversationPresence(*convOpt);
        }
        return convOpt;
    }

    std::optional<omnisphere::models::InternalConversation> InternalChatService::CreateGroupConversation(
        const omnisphere::models::SecurityContext& ctx,
        const omnisphere::dtos::CreateInternalGroupInput& input) const
    {
        RequireInternalChatLicense();
        AUTHORIZE(ctx, "MOD_INTERNAL_CHAT", "CORE_CHAT_GROUP_MANAGE");
        if (!m_repo || ctx.userCode.empty() || input.name.empty()) return std::nullopt;

        auto convOpt = m_repo->CreateGroupConversation(ctx.userCode, input.name, input.memberCodes);
        if (convOpt.has_value())
        {
            EnrichConversationPresence(*convOpt);

            // Notificar en tiempo real a los miembros sobre el nuevo grupo
            auto& broker = omnisphere::net::SubscriptionBroker::Instance();
            for (const auto& part : convOpt->participants)
            {
                boost::json::object ev;
                ev["EventType"] = "CONVERSATION_CREATED";
                ev["ConversationEntry"] = convOpt->entry;
                ev["UserCode"] = ctx.userCode;
                boost::json::object dataPayload;
                dataPayload["OnInternalChatEvent"] = std::move(ev);
                broker.Publish("internal_chat:" + part.userCode, dataPayload);
            }
        }
        return convOpt;
    }

    std::vector<omnisphere::models::InternalMessage> InternalChatService::GetMessages(
        const omnisphere::models::SecurityContext& ctx,
        int conversationEntry,
        int limit,
        std::optional<int> beforeEntry) const
    {
        RequireInternalChatLicense();
        AUTHORIZE(ctx, "MOD_INTERNAL_CHAT", "CORE_CHAT_VIEW");
        if (!m_repo || ctx.userCode.empty() || conversationEntry <= 0) return {};

        if (!m_repo->IsActiveParticipant(conversationEntry, ctx.userCode))
        {
            throw std::runtime_error("Acceso denegado: no perteneces a esta conversación.");
        }

        return m_repo->GetMessages(conversationEntry, ctx.userCode, limit, beforeEntry);
    }

    std::optional<omnisphere::models::InternalMessage> InternalChatService::SendMessage(
        const omnisphere::models::SecurityContext& ctx,
        const omnisphere::dtos::SendInternalMessageInput& input) const
    {
        RequireInternalChatLicense();
        AUTHORIZE(ctx, "MOD_INTERNAL_CHAT", "CORE_CHAT_SEND");
        if (!m_repo || ctx.userCode.empty() || input.conversationEntry <= 0) return std::nullopt;
        if (input.content.empty() && (!input.mediaUrl.has_value() || input.mediaUrl->empty()))
        {
            return std::nullopt;
        }

        if (!m_repo->IsActiveParticipant(input.conversationEntry, ctx.userCode))
        {
            throw std::runtime_error("Acceso denegado: no perteneces a esta conversación.");
        }

        auto createdOpt = m_repo->CreateMessage(ctx.userCode, input);
        if (!createdOpt.has_value()) return std::nullopt;

        auto participants = m_repo->GetParticipants(input.conversationEntry);
        auto& broker = omnisphere::net::SubscriptionBroker::Instance();

        boost::json::object msgPayload = SerializeMessagePayload(*createdOpt);
        std::vector<std::string> notifTargets;
        for (const auto& part : participants)
        {
            boost::json::object ev;
            ev["EventType"] = "MESSAGE_CREATED";
            ev["ConversationEntry"] = input.conversationEntry;
            ev["UserCode"] = ctx.userCode;
            ev["Message"] = msgPayload;

            boost::json::object dataPayload;
            dataPayload["OnInternalChatEvent"] = std::move(ev);
            broker.Publish("internal_chat:" + part.userCode, dataPayload);

            if (part.userCode != ctx.userCode)
            {
                notifTargets.push_back(part.userCode);
            }
        }

        if (m_notifService && !notifTargets.empty())
        {
            try
            {
                std::string preview = createdOpt->content;
                if (preview.size() > 120) preview = preview.substr(0, 117) + "...";

                boost::json::object meta;
                meta["senderCode"] = ctx.userCode;
                meta["senderName"] = createdOpt->senderUserName;
                meta["conversationEntry"] = input.conversationEntry;
                meta["messagePreview"] = preview;

                m_notifService->EmitTargetedEvent(
                    "INTERNAL_CHAT_MESSAGE",
                    "Mensaje de " + createdOpt->senderUserName,
                    preview,
                    notifTargets,
                    std::to_string(input.conversationEntry),
                    boost::json::serialize(meta),
                    ctx.userCode
                );
            }
            catch (...) {}
        }

        return createdOpt;
    }

    bool InternalChatService::MarkConversationRead(
        const omnisphere::models::SecurityContext& ctx,
        int conversationEntry) const
    {
        RequireInternalChatLicense();
        AUTHORIZE(ctx, "MOD_INTERNAL_CHAT", "CORE_CHAT_VIEW");
        if (!m_repo || ctx.userCode.empty() || conversationEntry <= 0) return false;

        if (!m_repo->IsActiveParticipant(conversationEntry, ctx.userCode))
        {
            return false;
        }

        int lastReadEntry = m_repo->MarkConversationRead(conversationEntry, ctx.userCode);
        auto participants = m_repo->GetParticipants(conversationEntry);
        auto& broker = omnisphere::net::SubscriptionBroker::Instance();

        for (const auto& part : participants)
        {
            boost::json::object ev;
            ev["EventType"] = "CONVERSATION_READ";
            ev["ConversationEntry"] = conversationEntry;
            ev["UserCode"] = ctx.userCode;
            ev["LastReadMessageEntry"] = lastReadEntry;

            boost::json::object dataPayload;
            dataPayload["OnInternalChatEvent"] = std::move(ev);
            broker.Publish("internal_chat:" + part.userCode, dataPayload);
        }

        return true;
    }
} // namespace omnisphere::services
