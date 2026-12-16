#pragma once
#include <boost/describe.hpp>
#include <string>
#include <optional>

namespace omnisphere::dtos
{
    struct SaveNotificationTemplateInput
    {
        std::string code;
        std::string typeCode;
        std::optional<std::string> channel;
        std::optional<std::string> locale;
        std::string titleTemplate;
        std::string messageTemplate;
        std::optional<std::string> variablesJson;
        std::optional<bool> isActive;
        std::optional<std::string> userCode;
    };

    BOOST_DESCRIBE_STRUCT(SaveNotificationTemplateInput, (), (
        code,
        typeCode,
        channel,
        locale,
        titleTemplate,
        messageTemplate,
        variablesJson,
        isActive,
        userCode
    ))
} // namespace omnisphere::dtos

