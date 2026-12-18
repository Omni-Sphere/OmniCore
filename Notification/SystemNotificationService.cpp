#include "Notification/SystemNotificationService.hpp"
#include <OmniCore/Authorization/AuthGuard.hpp>
#include <OmniUtils/Http/SubscriptionBroker.hpp>
#include <boost/json.hpp>
#include <iostream>

namespace omnisphere::services
{
    SystemNotificationService::SystemNotificationService(
        std::shared_ptr<omnisphere::repositories::SystemNotificationRepository> repo,
        std::shared_ptr<omnisphere::services::Authorization> authService)
        : m_repo(std::move(repo)), m_authService(std::move(authService))
    {
    }

    SystemNotificationService::SystemNotificationService(
        std::shared_ptr<omnisphere::data::DatabasePool> dbPool,
        std::shared_ptr<omnisphere::services::Authorization> authService)
        : m_repo(std::make_shared<omnisphere::repositories::SystemNotificationRepository>(dbPool)),
          m_templateService(std::make_shared<omnisphere::services::NotificationTemplateService>(dbPool, authService)),
          m_authService(std::move(authService))
    {
    }

    void SystemNotificationService::SetDispatchCallback(std::function<void(const omnisphere::models::AppNotification&)> cb)
    {
        m_onNotificationDispatched = std::move(cb);
    }

    bool SystemNotificationService::EmitEvent(
        const std::string& typeCode,
        const std::string& title,
        const std::string& message,
        const std::optional<std::string>& referenceId,
        const std::string& metadataJson,
        const std::string& createdBy)
    {
        if (!m_repo) return false;

        // 1. Validar si el tipo está configurado y habilitado
        auto configOpt = m_repo->GetTypeConfigByCode(typeCode);
        if (!configOpt.has_value())
        {
            std::cerr << "[SystemNotificationService] Tipo de notificación desconocido: " << typeCode << std::endl;
            return false;
        }

        if (!configOpt->isEnabled)
        {
            // Tipo deshabilitado administrativamente
            return true;
        }

        // 2. Resolver plantilla dinámica desde BD (si existe) con interpolación {{variable}}
        std::string metaStr = metadataJson.empty() ? "{}" : metadataJson;
        std::string resolvedTitle = title;
        std::string resolvedMessage = message;
        if (m_templateService)
        {
            auto tplOpt = m_templateService->GetActiveByTypeCode(typeCode, "IN_APP", "es");
            if (tplOpt.has_value())
            {
                if (!tplOpt->titleTemplate.empty())
                {
                    resolvedTitle = NotificationTemplateService::RenderTemplate(tplOpt->titleTemplate, metaStr);
                }
                if (!tplOpt->messageTemplate.empty())
                {
                    resolvedMessage = NotificationTemplateService::RenderTemplate(tplOpt->messageTemplate, metaStr);
                }
            }
        }

        // 3. Crear el registro maestro de la notificación en BD
        std::string notifCode = m_repo->CreateNotification(typeCode, resolvedTitle, resolvedMessage, referenceId, metaStr, createdBy);
        if (notifCode.empty())
        {
            return false;
        }

        // 4. Obtener usuarios autorizados según el permiso configurado
        auto recipients = m_repo->GetUsersWithPermission(configOpt->requiredPermission);
        if (!recipients.empty())
        {
            m_repo->AddRecipients(notifCode, recipients);
        }

        // 5. Despachar por WebSocket (graphql-transport-ws) únicamente a destinatarios autorizados
        if (!recipients.empty())
        {
            try
            {
                boost::json::object notifObj;
                notifObj["Code"] = notifCode;
                notifObj["TypeCode"] = typeCode;
                notifObj["Title"] = resolvedTitle;
                notifObj["Message"] = resolvedMessage;
                notifObj["ReferenceId"] = referenceId.has_value() ? boost::json::value(*referenceId) : boost::json::value(nullptr);
                notifObj["MetadataJson"] = metaStr;
                notifObj["IsRead"] = false;

                boost::json::object dataPayload;
                dataPayload["OnNotification"] = notifObj;

                auto& broker = omnisphere::net::SubscriptionBroker::Instance();
                for (const auto& uCode : recipients)
                {
                    if (!uCode.empty())
                    {
                        broker.Publish("notifications:" + uCode, dataPayload);
                    }
                }
            }
            catch (const std::exception& wsEx)
            {
                std::cerr << "[SystemNotificationService] Error al despachar WebSocket: " << wsEx.what() << std::endl;
            }
        }

        // 5. Notificar callback adicional si está registrado
        if (m_onNotificationDispatched)
        {
            omnisphere::models::AppNotification item;
            item.code = notifCode;
            item.typeCode = typeCode;
            item.title = title;
            item.message = message;
            item.referenceId = referenceId;
            item.metadataJson = metaStr;
            item.createdBy = createdBy;
            item.isRead = false;

            try
            {
                m_onNotificationDispatched(item);
            }
            catch (const std::exception& ex)
            {
                std::cerr << "[SystemNotificationService] Error al despachar SSE: " << ex.what() << std::endl;
            }
        }

        return true;
    }

    bool SystemNotificationService::EmitTargetedEvent(
        const std::string& typeCode,
        const std::string& title,
        const std::string& message,
        const std::vector<std::string>& targetUserCodes,
        const std::optional<std::string>& referenceId,
        const std::string& metadataJson,
        const std::string& createdBy)
    {
        if (!m_repo || targetUserCodes.empty()) return false;

        auto configOpt = m_repo->GetTypeConfigByCode(typeCode);
        if (!configOpt.has_value() || !configOpt->isEnabled)
        {
            return false;
        }

        // Intersecar targetUserCodes con los usuarios autorizados para este permiso
        auto permitted = m_repo->GetUsersWithPermission(configOpt->requiredPermission);
        std::vector<std::string> recipients;
        for (const auto& target : targetUserCodes)
        {
            if (target.empty()) continue;
            for (const auto& p : permitted)
            {
                if (p == target)
                {
                    recipients.push_back(target);
                    break;
                }
            }
        }
        if (recipients.empty()) return true;

        std::string metaStr = metadataJson.empty() ? "{}" : metadataJson;
        std::string resolvedTitle = title;
        std::string resolvedMessage = message;
        if (m_templateService)
        {
            auto tplOpt = m_templateService->GetActiveByTypeCode(typeCode, "IN_APP", "es");
            if (tplOpt.has_value())
            {
                if (!tplOpt->titleTemplate.empty())
                    resolvedTitle = NotificationTemplateService::RenderTemplate(tplOpt->titleTemplate, metaStr);
                if (!tplOpt->messageTemplate.empty())
                    resolvedMessage = NotificationTemplateService::RenderTemplate(tplOpt->messageTemplate, metaStr);
            }
        }

        std::string notifCode = m_repo->CreateNotification(typeCode, resolvedTitle, resolvedMessage, referenceId, metaStr, createdBy);
        if (notifCode.empty()) return false;

        m_repo->AddRecipients(notifCode, recipients);

        try
        {
            boost::json::object notifObj;
            notifObj["Code"] = notifCode;
            notifObj["TypeCode"] = typeCode;
            notifObj["Title"] = resolvedTitle;
            notifObj["Message"] = resolvedMessage;
            notifObj["ReferenceId"] = referenceId.has_value() ? boost::json::value(*referenceId) : boost::json::value(nullptr);
            notifObj["MetadataJson"] = metaStr;
            notifObj["IsRead"] = false;

            boost::json::object dataPayload;
            dataPayload["OnNotification"] = notifObj;

            auto& broker = omnisphere::net::SubscriptionBroker::Instance();
            for (const auto& uCode : recipients)
            {
                broker.Publish("notifications:" + uCode, dataPayload);
            }
        }
        catch (...) {}

        return true;
    }

    std::vector<omnisphere::models::NotificationTypeConfig> SystemNotificationService::GetTypeConfigs(
        const omnisphere::models::SecurityContext& ctx) const
    {
        AUTHORIZE(ctx, "MOD_INTEGRATIONS", "CORE_NOTIF_CONFIG");
        return m_repo ? m_repo->GetTypeConfigs() : std::vector<omnisphere::models::NotificationTypeConfig>{};
    }

    bool SystemNotificationService::UpdateTypeConfig(
        const omnisphere::models::SecurityContext& ctx,
        const omnisphere::dtos::UpdateNotificationTypeConfigInput& input,
        const std::vector<std::string>& mutationFields) const
    {
        AUTHORIZE(ctx, "MOD_INTEGRATIONS", "CORE_NOTIF_CONFIG");
        return m_repo ? m_repo->UpdateTypeConfig(input, mutationFields) : false;
    }

    std::vector<omnisphere::models::AppNotification> SystemNotificationService::GetMyNotifications(
        const omnisphere::models::SecurityContext& ctx,
        bool unreadOnly,
        int limit) const
    {
        if (!ctx.isAuthenticated() || ctx.userCode.empty() || !m_repo)
        {
            return {};
        }
        return m_repo->GetUserNotifications(ctx.userCode, unreadOnly, limit);
    }

    int SystemNotificationService::GetMyUnreadCount(const omnisphere::models::SecurityContext& ctx) const
    {
        if (!ctx.isAuthenticated() || ctx.userCode.empty() || !m_repo)
        {
            return 0;
        }
        return m_repo->GetUserUnreadCount(ctx.userCode);
    }

    bool SystemNotificationService::MarkAsRead(const omnisphere::models::SecurityContext& ctx, const std::string& notificationCode) const
    {
        if (!ctx.isAuthenticated() || ctx.userCode.empty() || !m_repo)
        {
            return false;
        }
        return m_repo->MarkAsRead(notificationCode, ctx.userCode);
    }

    bool SystemNotificationService::MarkAllAsRead(const omnisphere::models::SecurityContext& ctx) const
    {
        if (!ctx.isAuthenticated() || ctx.userCode.empty() || !m_repo)
        {
            return false;
        }
        return m_repo->MarkAllAsRead(ctx.userCode);
    }
} // namespace omnisphere::services

