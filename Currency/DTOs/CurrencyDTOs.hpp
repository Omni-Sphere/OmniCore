#pragma once

#include <boost/describe.hpp>
#include <optional>
#include <string>

namespace omnisphere::dtos {

struct GetCurrency {
  std::optional<int> Entry;
  std::optional<std::string> Code;
  std::optional<bool> IsActive;
};

struct CreateCurrency {
  std::string Code;
  std::string Name;
  bool IsActive{true};
  std::string CreatedBy{"system"};
};

struct UpdateCurrency {
  int Entry{0};
  std::optional<std::string> Code;
  std::optional<std::string> Name;
  std::optional<bool> IsActive;
  std::optional<std::string> LastUpdatedBy;
  std::optional<std::string> UpdateDate;
};

BOOST_DESCRIBE_STRUCT(CreateCurrency, (), (Code, Name, IsActive, CreatedBy))
BOOST_DESCRIBE_STRUCT(UpdateCurrency, (), (Entry, Code, Name, IsActive, LastUpdatedBy, UpdateDate))

} // namespace omnisphere::dtos
