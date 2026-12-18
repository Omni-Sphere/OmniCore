#pragma once
#include <boost/describe.hpp>
#include <optional>
#include <string>
#include <vector>

namespace omnisphere::dtos
{
    struct SendInternalMessageInput
    {
        int conversationEntry = 0;
        std::string content;
        std::optional<std::string> messageType;
        std::optional<std::string> mediaUrl;
        std::optional<std::string> mediaFileName;
        std::optional<int> replyToMessageEntry;
    };

    BOOST_DESCRIBE_STRUCT(SendInternalMessageInput, (), (
        conversationEntry,
        content,
        messageType,
        mediaUrl,
        mediaFileName,
        replyToMessageEntry
    ))

    struct CreateInternalGroupInput
    {
        std::string name;
        std::vector<std::string> memberCodes;
    };

    BOOST_DESCRIBE_STRUCT(CreateInternalGroupInput, (), (
        name,
        memberCodes
    ))
} // namespace omnisphere::dtos

