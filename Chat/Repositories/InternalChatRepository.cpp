#include "Chat/Repositories/InternalChatRepository.hpp"
#include <OmniData/DataMapper.hpp>
#include <chrono>
#include <iostream>
#include <unordered_set>

namespace omnisphere::repositories
{
    InternalChatRepository::InternalChatRepository(std::shared_ptr<omnisphere::data::DatabasePool> dbPool)
        : m_dbPool(std::move(dbPool))
    {
    }

    std::vector<omnisphere::models::InternalChatDirectoryUser> InternalChatRepository::GetDirectoryUsers(
        const std::string& excludeUserCode) const
    {
        if (!m_dbPool) return {};
        try
        {
            auto conn = m_dbPool->Acquire();
            std::string sql = R"(
                SELECT u."Code",
                       COALESCE(NULLIF(TRIM(u."Name"), ''), u."Code") AS "Name",
                       u."Email",
                       u."RoleCode"
                FROM "Users" u
                WHERE u."IsActive" = true
                  AND COALESCE(u."IsCanceled", false) = false
                  AND u."Code" <> ?
                ORDER BY COALESCE(NULLIF(TRIM(u."Name"), ''), u."Code") ASC
            )";
            auto dt = conn->FetchPrepared(sql, { omnisphere::types::MakeSQLParam(excludeUserCode) });
            return omnisphere::types::DataTableToModels<omnisphere::models::InternalChatDirectoryUser>(dt);
        }
        catch (const std::exception& ex)
        {
            std::cerr << "[InternalChatRepository::GetDirectoryUsers Exception] " << ex.what() << std::endl;
            return {};
        }
    }

    std::string InternalChatRepository::GetUserDisplayName(const std::string& userCode) const
    {
        if (!m_dbPool || userCode.empty()) return userCode;
        try
        {
            auto conn = m_dbPool->Acquire();
            std::string sql = R"(
                SELECT COALESCE(NULLIF(TRIM("Name"), ''), "Code") AS "Name"
                FROM "Users"
                WHERE "Code" = ?
                LIMIT 1
            )";
            auto dt = conn->FetchPrepared(sql, { omnisphere::types::MakeSQLParam(userCode) });
            if (!dt.IsEmpty())
            {
                auto u = omnisphere::types::FromDataRow<omnisphere::models::InternalChatDirectoryUser>(dt[0]);
                if (!u.name.empty()) return u.name;
            }
        }
        catch (...) {}
        return userCode;
    }

    std::vector<omnisphere::models::InternalParticipant> InternalChatRepository::GetParticipants(int conversationEntry) const
    {
        if (!m_dbPool || conversationEntry <= 0) return {};
        try
        {
            auto conn = m_dbPool->Acquire();
            std::string sql = R"(
                SELECT p."Entry",
                       p."ConversationEntry",
                       p."UserCode",
                       COALESCE(NULLIF(TRIM(u."Name"), ''), p."UserCode") AS "UserName",
                       p."UnreadCount",
                       p."LastReadMessageEntry",
                       TO_CHAR(p."LastReadDate", 'YYYY-MM-DD"T"HH24:MI:SS') AS "LastReadDate"
                FROM "InternalConversationParticipants" p
                LEFT JOIN "Users" u ON u."Code" = p."UserCode"
                WHERE p."ConversationEntry" = ? AND p."IsActive" = true
                ORDER BY p."Entry" ASC
            )";
            auto dt = conn->FetchPrepared(sql, { omnisphere::types::MakeSQLParam(conversationEntry) });
            return omnisphere::types::DataTableToModels<omnisphere::models::InternalParticipant>(dt);
        }
        catch (const std::exception& ex)
        {
            std::cerr << "[InternalChatRepository::GetParticipants Exception] " << ex.what() << std::endl;
            return {};
        }
    }

    bool InternalChatRepository::IsActiveParticipant(int conversationEntry, const std::string& userCode) const
    {
        if (!m_dbPool || conversationEntry <= 0 || userCode.empty()) return false;
        try
        {
            auto conn = m_dbPool->Acquire();
            std::string sql = R"(
                SELECT "Entry"
                FROM "InternalConversationParticipants"
                WHERE "ConversationEntry" = ? AND "UserCode" = ? AND "IsActive" = true
                LIMIT 1
            )";
            auto dt = conn->FetchPrepared(sql, {
                omnisphere::types::MakeSQLParam(conversationEntry),
                omnisphere::types::MakeSQLParam(userCode)
            });
            return !dt.IsEmpty();
        }
        catch (...)
        {
            return false;
        }
    }

    std::vector<omnisphere::models::InternalConversation> InternalChatRepository::GetUserConversations(
        const std::string& userCode) const
    {
        if (!m_dbPool || userCode.empty()) return {};
        try
        {
            auto conn = m_dbPool->Acquire();
            std::string sql = R"(
                SELECT c."Entry",
                       c."Code",
                       c."Type",
                       c."Name",
                       peer."UserCode" AS "PeerUserCode",
                       COALESCE(NULLIF(TRIM(pu."Name"), ''), peer."UserCode") AS "PeerUserName",
                       me."UnreadCount" AS "UnreadCount",
                       c."LastMessageText",
                       TO_CHAR(c."LastMessageDate", 'YYYY-MM-DD"T"HH24:MI:SS') AS "LastMessageDate",
                       c."LastSenderCode",
                       c."IsActive",
                       c."CreatedBy",
                       TO_CHAR(c."CreateDate", 'YYYY-MM-DD"T"HH24:MI:SS') AS "CreateDate"
                FROM "InternalConversations" c
                INNER JOIN "InternalConversationParticipants" me
                    ON me."ConversationEntry" = c."Entry"
                    AND me."UserCode" = ?
                    AND me."IsActive" = true
                LEFT JOIN LATERAL (
                    SELECT p2."UserCode"
                    FROM "InternalConversationParticipants" p2
                    WHERE p2."ConversationEntry" = c."Entry"
                      AND p2."UserCode" <> ?
                      AND p2."IsActive" = true
                    ORDER BY p2."Entry" ASC
                    LIMIT 1
                ) peer ON c."Type" = 'DIRECT'
                LEFT JOIN "Users" pu ON pu."Code" = peer."UserCode"
                WHERE c."IsActive" = true
                ORDER BY COALESCE(c."LastMessageDate", c."CreateDate") DESC, c."Entry" DESC
            )";
            auto dt = conn->FetchPrepared(sql, {
                omnisphere::types::MakeSQLParam(userCode),
                omnisphere::types::MakeSQLParam(userCode)
            });
            auto list = omnisphere::types::DataTableToModels<omnisphere::models::InternalConversation>(dt);
            for (auto& item : list)
            {
                item.participants = GetParticipants(item.entry);
            }
            return list;
        }
        catch (const std::exception& ex)
        {
            std::cerr << "[InternalChatRepository::GetUserConversations Exception] " << ex.what() << std::endl;
            return {};
        }
    }

    std::optional<omnisphere::models::InternalConversation> InternalChatRepository::GetConversationForUser(
        int conversationEntry,
        const std::string& userCode) const
    {
        if (!m_dbPool || conversationEntry <= 0 || userCode.empty()) return std::nullopt;
        try
        {
            auto conn = m_dbPool->Acquire();
            std::string sql = R"(
                SELECT c."Entry",
                       c."Code",
                       c."Type",
                       c."Name",
                       peer."UserCode" AS "PeerUserCode",
                       COALESCE(NULLIF(TRIM(pu."Name"), ''), peer."UserCode") AS "PeerUserName",
                       me."UnreadCount" AS "UnreadCount",
                       c."LastMessageText",
                       TO_CHAR(c."LastMessageDate", 'YYYY-MM-DD"T"HH24:MI:SS') AS "LastMessageDate",
                       c."LastSenderCode",
                       c."IsActive",
                       c."CreatedBy",
                       TO_CHAR(c."CreateDate", 'YYYY-MM-DD"T"HH24:MI:SS') AS "CreateDate"
                FROM "InternalConversations" c
                INNER JOIN "InternalConversationParticipants" me
                    ON me."ConversationEntry" = c."Entry"
                    AND me."UserCode" = ?
                    AND me."IsActive" = true
                LEFT JOIN LATERAL (
                    SELECT p2."UserCode"
                    FROM "InternalConversationParticipants" p2
                    WHERE p2."ConversationEntry" = c."Entry"
                      AND p2."UserCode" <> ?
                      AND p2."IsActive" = true
                    ORDER BY p2."Entry" ASC
                    LIMIT 1
                ) peer ON c."Type" = 'DIRECT'
                LEFT JOIN "Users" pu ON pu."Code" = peer."UserCode"
                WHERE c."Entry" = ? AND c."IsActive" = true
                LIMIT 1
            )";
            auto dt = conn->FetchPrepared(sql, {
                omnisphere::types::MakeSQLParam(userCode),
                omnisphere::types::MakeSQLParam(userCode),
                omnisphere::types::MakeSQLParam(conversationEntry)
            });
            if (dt.IsEmpty()) return std::nullopt;
            auto conv = omnisphere::types::FromDataRow<omnisphere::models::InternalConversation>(dt[0]);
            conv.participants = GetParticipants(conv.entry);
            return conv;
        }
        catch (const std::exception& ex)
        {
            std::cerr << "[InternalChatRepository::GetConversationForUser Exception] " << ex.what() << std::endl;
            return std::nullopt;
        }
    }

    std::optional<omnisphere::models::InternalConversation> InternalChatRepository::GetOrCreateDirectConversation(
        const std::string& currentUserCode,
        const std::string& targetUserCode) const
    {
        if (!m_dbPool || currentUserCode.empty() || targetUserCode.empty() || currentUserCode == targetUserCode)
        {
            return std::nullopt;
        }

        try
        {
            auto conn = m_dbPool->Acquire();
            std::string findSql = R"(
                SELECT c."Entry"
                FROM "InternalConversations" c
                INNER JOIN "InternalConversationParticipants" p1
                    ON p1."ConversationEntry" = c."Entry" AND p1."UserCode" = ? AND p1."IsActive" = true
                INNER JOIN "InternalConversationParticipants" p2
                    ON p2."ConversationEntry" = c."Entry" AND p2."UserCode" = ? AND p2."IsActive" = true
                WHERE c."Type" = 'DIRECT' AND c."IsActive" = true
                ORDER BY c."Entry" ASC
                LIMIT 1
            )";
            auto existingDt = conn->FetchPrepared(findSql, {
                omnisphere::types::MakeSQLParam(currentUserCode),
                omnisphere::types::MakeSQLParam(targetUserCode)
            });
            if (!existingDt.IsEmpty())
            {
                auto found = omnisphere::types::FromDataRow<omnisphere::models::InternalConversation>(existingDt[0]);
                return GetConversationForUser(found.entry, currentUserCode);
            }

            std::string code = "INC_" + std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::system_clock::now().time_since_epoch()).count());

            std::string insSql = R"(
                INSERT INTO "InternalConversations" ("Code", "Type", "CreatedBy")
                VALUES (?, 'DIRECT', ?)
                RETURNING "Entry"
            )";
            auto insDt = conn->FetchPrepared(insSql, {
                omnisphere::types::MakeSQLParam(code),
                omnisphere::types::MakeSQLParam(currentUserCode)
            });
            if (insDt.IsEmpty()) return std::nullopt;
            int newEntry = omnisphere::types::FromDataRow<omnisphere::models::InternalConversation>(insDt[0]).entry;

            std::string partSql = R"(
                INSERT INTO "InternalConversationParticipants" ("ConversationEntry", "UserCode", "UnreadCount", "IsActive")
                VALUES (?, ?, 0, true)
                ON CONFLICT ("ConversationEntry", "UserCode") DO UPDATE SET "IsActive" = true
            )";
            conn->RunPrepared(partSql, {
                omnisphere::types::MakeSQLParam(newEntry),
                omnisphere::types::MakeSQLParam(currentUserCode)
            });
            conn->RunPrepared(partSql, {
                omnisphere::types::MakeSQLParam(newEntry),
                omnisphere::types::MakeSQLParam(targetUserCode)
            });

            return GetConversationForUser(newEntry, currentUserCode);
        }
        catch (const std::exception& ex)
        {
            std::cerr << "[InternalChatRepository::GetOrCreateDirectConversation Exception] " << ex.what() << std::endl;
            return std::nullopt;
        }
    }

    std::optional<omnisphere::models::InternalConversation> InternalChatRepository::CreateGroupConversation(
        const std::string& creatorUserCode,
        const std::string& name,
        const std::vector<std::string>& memberCodes) const
    {
        if (!m_dbPool || creatorUserCode.empty() || name.empty()) return std::nullopt;
        try
        {
            auto conn = m_dbPool->Acquire();
            std::string code = "INC_" + std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::system_clock::now().time_since_epoch()).count());

            std::string insSql = R"(
                INSERT INTO "InternalConversations" ("Code", "Type", "Name", "CreatedBy")
                VALUES (?, 'GROUP', ?, ?)
                RETURNING "Entry"
            )";
            auto insDt = conn->FetchPrepared(insSql, {
                omnisphere::types::MakeSQLParam(code),
                omnisphere::types::MakeSQLParam(name),
                omnisphere::types::MakeSQLParam(creatorUserCode)
            });
            if (insDt.IsEmpty()) return std::nullopt;
            int newEntry = omnisphere::types::FromDataRow<omnisphere::models::InternalConversation>(insDt[0]).entry;

            std::unordered_set<std::string> uniqueMembers;
            uniqueMembers.insert(creatorUserCode);
            for (const auto& m : memberCodes)
            {
                if (!m.empty()) uniqueMembers.insert(m);
            }

            std::string partSql = R"(
                INSERT INTO "InternalConversationParticipants" ("ConversationEntry", "UserCode", "UnreadCount", "IsActive")
                VALUES (?, ?, 0, true)
                ON CONFLICT ("ConversationEntry", "UserCode") DO UPDATE SET "IsActive" = true
            )";
            for (const auto& mCode : uniqueMembers)
            {
                conn->RunPrepared(partSql, {
                    omnisphere::types::MakeSQLParam(newEntry),
                    omnisphere::types::MakeSQLParam(mCode)
                });
            }

            return GetConversationForUser(newEntry, creatorUserCode);
        }
        catch (const std::exception& ex)
        {
            std::cerr << "[InternalChatRepository::CreateGroupConversation Exception] " << ex.what() << std::endl;
            return std::nullopt;
        }
    }

    std::vector<omnisphere::models::InternalMessage> InternalChatRepository::GetMessages(
        int conversationEntry,
        const std::string& viewerUserCode,
        int limit,
        std::optional<int> beforeEntry) const
    {
        if (!m_dbPool || conversationEntry <= 0) return {};
        try
        {
            auto conn = m_dbPool->Acquire();
            int safeLimit = (limit <= 0 || limit > 200) ? 60 : limit;

            std::string sql = R"(
                SELECT sub."Entry",
                       sub."Code",
                       sub."ConversationEntry",
                       sub."SenderUserCode",
                       sub."SenderUserName",
                       sub."MessageType",
                       sub."Content",
                       sub."MediaUrl",
                       sub."MediaFileName",
                       sub."ReplyToMessageEntry",
                       sub."IsEdited",
                       sub."IsDeleted",
                       sub."IsReadByPeer",
                       sub."CreateDate"
                FROM (
                    SELECT m."Entry",
                           m."Code",
                           m."ConversationEntry",
                           m."SenderUserCode",
                           COALESCE(NULLIF(TRIM(u."Name"), ''), m."SenderUserCode") AS "SenderUserName",
                           m."MessageType",
                           m."Content",
                           m."MediaUrl",
                           m."MediaFileName",
                           m."ReplyToMessageEntry",
                           m."IsEdited",
                           m."IsDeleted",
                           EXISTS (
                               SELECT 1
                               FROM "InternalConversationParticipants" rp
                               WHERE rp."ConversationEntry" = m."ConversationEntry"
                                 AND rp."UserCode" <> m."SenderUserCode"
                                 AND rp."IsActive" = true
                                 AND COALESCE(rp."LastReadMessageEntry", 0) >= m."Entry"
                           ) AS "IsReadByPeer",
                           TO_CHAR(m."CreateDate", 'YYYY-MM-DD"T"HH24:MI:SS') AS "CreateDate"
                    FROM "InternalMessages" m
                    LEFT JOIN "Users" u ON u."Code" = m."SenderUserCode"
                    WHERE m."ConversationEntry" = ?
                      AND m."IsDeleted" = false
            )";

            std::vector<omnisphere::types::SQLParam> params;
            params.push_back(omnisphere::types::MakeSQLParam(conversationEntry));

            if (beforeEntry.has_value() && *beforeEntry > 0)
            {
                sql += " AND m.\"Entry\" < ? ";
                params.push_back(omnisphere::types::MakeSQLParam(*beforeEntry));
            }

            sql += R"(
                    ORDER BY m."Entry" DESC
                    LIMIT ?
                ) sub
                ORDER BY sub."Entry" ASC
            )";
            params.push_back(omnisphere::types::MakeSQLParam(safeLimit));
            (void)viewerUserCode;

            auto dt = conn->FetchPrepared(sql, params);
            return omnisphere::types::DataTableToModels<omnisphere::models::InternalMessage>(dt);
        }
        catch (const std::exception& ex)
        {
            std::cerr << "[InternalChatRepository::GetMessages Exception] " << ex.what() << std::endl;
            return {};
        }
    }

    std::optional<omnisphere::models::InternalMessage> InternalChatRepository::CreateMessage(
        const std::string& senderUserCode,
        const omnisphere::dtos::SendInternalMessageInput& input) const
    {
        if (!m_dbPool || senderUserCode.empty() || input.conversationEntry <= 0) return std::nullopt;
        try
        {
            auto conn = m_dbPool->Acquire();
            std::string code = "INM_" + std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::system_clock::now().time_since_epoch()).count());
            std::string msgType = (input.messageType.has_value() && !input.messageType->empty())
                ? *input.messageType : "TEXT";

            std::string insSql = R"(
                INSERT INTO "InternalMessages"
                    ("Code", "ConversationEntry", "SenderUserCode", "MessageType", "Content",
                     "MediaUrl", "MediaFileName", "ReplyToMessageEntry")
                VALUES (?, ?, ?, ?, ?, ?, ?, ?)
                RETURNING "Entry",
                          "Code",
                          "ConversationEntry",
                          "SenderUserCode",
                          "MessageType",
                          "Content",
                          "MediaUrl",
                          "MediaFileName",
                          "ReplyToMessageEntry",
                          "IsEdited",
                          "IsDeleted",
                          TO_CHAR("CreateDate", 'YYYY-MM-DD"T"HH24:MI:SS') AS "CreateDate"
            )";

            auto dt = conn->FetchPrepared(insSql, {
                omnisphere::types::MakeSQLParam(code),
                omnisphere::types::MakeSQLParam(input.conversationEntry),
                omnisphere::types::MakeSQLParam(senderUserCode),
                omnisphere::types::MakeSQLParam(msgType),
                omnisphere::types::MakeSQLParam(input.content),
                omnisphere::types::MakeSQLParam(input.mediaUrl),
                omnisphere::types::MakeSQLParam(input.mediaFileName),
                omnisphere::types::MakeSQLParam(input.replyToMessageEntry)
            });
            if (dt.IsEmpty()) return std::nullopt;

            auto created = omnisphere::types::FromDataRow<omnisphere::models::InternalMessage>(dt[0]);
            created.senderUserName = GetUserDisplayName(senderUserCode);
            created.isReadByPeer = false;

            std::string preview = input.content;
            if (preview.empty() && input.mediaFileName.has_value())
            {
                preview = "[Archivo] " + *input.mediaFileName;
            }

            conn->RunPrepared(
                R"(UPDATE "InternalConversations"
                   SET "LastMessageText" = ?, "LastMessageDate" = CURRENT_TIMESTAMP,
                       "LastSenderCode" = ?, "UpdateDate" = CURRENT_TIMESTAMP
                   WHERE "Entry" = ?)",
                {
                    omnisphere::types::MakeSQLParam(preview),
                    omnisphere::types::MakeSQLParam(senderUserCode),
                    omnisphere::types::MakeSQLParam(input.conversationEntry)
                }
            );

            conn->RunPrepared(
                R"(UPDATE "InternalConversationParticipants"
                   SET "UnreadCount" = "UnreadCount" + 1
                   WHERE "ConversationEntry" = ? AND "UserCode" <> ? AND "IsActive" = true)",
                {
                    omnisphere::types::MakeSQLParam(input.conversationEntry),
                    omnisphere::types::MakeSQLParam(senderUserCode)
                }
            );

            conn->RunPrepared(
                R"(UPDATE "InternalConversationParticipants"
                   SET "UnreadCount" = 0, "LastReadMessageEntry" = ?, "LastReadDate" = CURRENT_TIMESTAMP
                   WHERE "ConversationEntry" = ? AND "UserCode" = ?)",
                {
                    omnisphere::types::MakeSQLParam(created.entry),
                    omnisphere::types::MakeSQLParam(input.conversationEntry),
                    omnisphere::types::MakeSQLParam(senderUserCode)
                }
            );

            return created;
        }
        catch (const std::exception& ex)
        {
            std::cerr << "[InternalChatRepository::CreateMessage Exception] " << ex.what() << std::endl;
            return std::nullopt;
        }
    }

    int InternalChatRepository::MarkConversationRead(int conversationEntry, const std::string& userCode) const
    {
        if (!m_dbPool || conversationEntry <= 0 || userCode.empty()) return 0;
        try
        {
            auto conn = m_dbPool->Acquire();
            int maxEntry = 0;
            auto maxDt = conn->FetchPrepared(
                R"(SELECT COALESCE(MAX("Entry"), 0) AS "Entry" FROM "InternalMessages" WHERE "ConversationEntry" = ?)",
                { omnisphere::types::MakeSQLParam(conversationEntry) }
            );
            if (!maxDt.IsEmpty())
            {
                maxEntry = omnisphere::types::FromDataRow<omnisphere::models::InternalMessage>(maxDt[0]).entry;
            }

            conn->RunPrepared(
                R"(UPDATE "InternalConversationParticipants"
                   SET "UnreadCount" = 0,
                       "LastReadMessageEntry" = CASE WHEN ? > 0 THEN ? ELSE "LastReadMessageEntry" END,
                       "LastReadDate" = CURRENT_TIMESTAMP
                   WHERE "ConversationEntry" = ? AND "UserCode" = ?)",
                {
                    omnisphere::types::MakeSQLParam(maxEntry),
                    omnisphere::types::MakeSQLParam(maxEntry),
                    omnisphere::types::MakeSQLParam(conversationEntry),
                    omnisphere::types::MakeSQLParam(userCode)
                }
            );
            return maxEntry;
        }
        catch (const std::exception& ex)
        {
            std::cerr << "[InternalChatRepository::MarkConversationRead Exception] " << ex.what() << std::endl;
            return 0;
        }
    }
} // namespace omnisphere::repositories
