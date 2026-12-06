#pragma once

#include <OmniCore/Base/BaseModel.hpp>
#include <boost/describe.hpp>
#include <optional>
#include <string>

namespace omnisphere::models {

class Currency : public omnisphere::models::BaseModel {
public:
  Currency() = default;
  Currency(int _Entry, std::string _Code, std::string _Name,
           bool _IsActive, std::string _CreatedBy, std::string _CreateDate,
           std::optional<std::string> _LastUpdatedBy,
           std::optional<std::string> _UpdateDate)
      : omnisphere::models::BaseModel(
            _Entry, std::move(_Code), std::move(_Name), std::move(_CreatedBy),
            std::move(_CreateDate), std::move(_LastUpdatedBy), std::move(_UpdateDate)),
        IsActive(_IsActive) {}

  bool IsActive{true};
};

BOOST_DESCRIBE_STRUCT(Currency, (omnisphere::models::BaseModel), (IsActive))

} // namespace omnisphere::models
