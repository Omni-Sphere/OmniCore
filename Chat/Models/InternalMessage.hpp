#pragma once
#include <boost/describe.hpp>
#include <optional>
#include <string>

namespace omnisphere::models
{
    struct InternalMessage
    {
        int entry = 0;
        std::string code;
        int conversationEntry = 0;
        std::string senderUserCode;
        std::string senderUserName;
        std::string messageType = "TEXT"; // "TEXT" | "IMAGE" | "FILE"
        std::string content;
        std::optional<std::string> mediaUrl;
        std::optional<std::string> mediaFileName;
        std::optional<int> replyToMessageEntry;
        bool isEdited = false;
        bool isDeleted = false;
        bool isReadByPeer = false;
        std::optional<std::string> createDate;
    };

    BOOST_DESCRIBE_STRUCT(InternalMessage, (), (
        entry,
        code,
        conversationEntry,
        senderUserCode,
        senderUserName,
        messageType,
        content,
        mediaUrl,
        mediaFileName,
        replyToMessageEntry,
        isEdited,
        isDeleted,
        isReadByPeer,
        createDate
    ))
} // namespace omnisphere::models

