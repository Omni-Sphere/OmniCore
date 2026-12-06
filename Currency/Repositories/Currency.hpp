#pragma once

#include "Currency/DTOs/CurrencyDTOs.hpp"
#include <OmniData/DataTable.hpp>
#include <OmniData/DatabasePool.hpp>
#include <memory>
#include <string>
#include <vector>

namespace omnisphere::repositories {

class Currency {
public:
  explicit Currency(std::shared_ptr<omnisphere::data::DatabasePool> dbPool);
  ~Currency();

  bool Create(const omnisphere::dtos::CreateCurrency& dto) const;
  bool Update(const omnisphere::dtos::UpdateCurrency& dto, const std::vector<std::string>& mutationFields = {}) const;
  omnisphere::types::DataTable Read(const omnisphere::dtos::GetCurrency& filter, const std::vector<std::string>& fields = {}) const;
  omnisphere::types::DataTable ReadAll(bool onlyActive = true, const std::vector<std::string>& fields = {}) const;

private:
  std::shared_ptr<omnisphere::data::DatabasePool> m_dbPool;
};

} // namespace omnisphere::repositories

