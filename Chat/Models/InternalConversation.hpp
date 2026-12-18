#pragma once
#include <boost/describe.hpp>
#include <optional>
#include <string>
#include <vector>

namespace omnisphere::models
{
    struct InternalChatDirectoryUser
    {
        std::string code;
        std::string name;
        std::optional<std::string> email;
        std::optional<std::string> roleCode;
        bool isOnline = false;
    };

    BOOST_DESCRIBE_STRUCT(InternalChatDirectoryUser, (), (
        code,
        name,
        email,
        roleCode,
        isOnline
    ))

    struct InternalParticipant
    {
        int entry = 0;
        int conversationEntry = 0;
        std::string userCode;
        std::string userName;
        int unreadCount = 0;
        std::optional<int> lastReadMessageEntry;
        std::optional<std::string> lastReadDate;
        bool isOnline = false;
    };

    BOOST_DESCRIBE_STRUCT(InternalParticipant, (), (
        entry,
        conversationEntry,
        userCode,
        userName,
        unreadCount,
        lastReadMessageEntry,
        lastReadDate,
        isOnline
    ))

    struct InternalConversation
    {
        int entry = 0;
        std::string code;
        std::string type = "DIRECT"; // "DIRECT" | "GROUP"
        std::optional<std::string> name;
        std::optional<std::string> peerUserCode;
        std::optional<std::string> peerUserName;
        bool peerIsOnline = false;
        int unreadCount = 0;
        std::optional<std::string> lastMessageText;
        std::optional<std::string> lastMessageDate;
        std::optional<std::string> lastSenderCode;
        bool isActive = true;
        std::string createdBy = "SYSTEM";
        std::optional<std::string> createDate;
        std::vector<InternalParticipant> participants;
    };

    BOOST_DESCRIBE_STRUCT(InternalConversation, (), (
        entry,
        code,
        type,
        name,
        peerUserCode,
        peerUserName,
        peerIsOnline,
        unreadCount,
        lastMessageText,
        lastMessageDate,
        lastSenderCode,
        isActive,
        createdBy,
        createDate,
        participants
    ))
} // namespace omnisphere::models

