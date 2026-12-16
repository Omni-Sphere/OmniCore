#pragma once
#include <boost/describe.hpp>
#include <string>
#include <optional>

namespace omnisphere::models
{
    struct NotificationTemplate
    {
        int entry = 0;
        std::string code;
        std::string typeCode;
        std::string channel = "IN_APP";
        std::string locale = "es";
        std::string titleTemplate;
        std::string messageTemplate;
        std::optional<std::string> variablesJson;
        bool isActive = true;
        std::string createdBy = "SYSTEM";
        std::optional<std::string> createDate;
        std::optional<std::string> lastUpdatedBy;
        std::optional<std::string> updateDate;
    };

    BOOST_DESCRIBE_STRUCT(NotificationTemplate, (), (
        entry,
        code,
        typeCode,
        channel,
        locale,
        titleTemplate,
        messageTemplate,
        variablesJson,
        isActive,
        createdBy,
        createDate,
        lastUpdatedBy,
        updateDate
    ))
} // namespace omnisphere::models

