#pragma once

#include "Authorization/Authorization.hpp"
#include "Authorization/Models/SecurityContext.hpp"
#include "Currency/DTOs/CurrencyDTOs.hpp"
#include "Currency/Models/Currency.hpp"
#include "Currency/Repositories/Currency.hpp"
#include <OmniData/DatabasePool.hpp>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace omnisphere::services {

class Currency {
public:
  explicit Currency(std::shared_ptr<omnisphere::data::DatabasePool> dbPool,
                    std::shared_ptr<omnisphere::services::Authorization> authService = nullptr);
  ~Currency();

  std::optional<omnisphere::models::Currency>
  GetOptional(const omnisphere::dtos::GetCurrency& filter, const std::vector<std::string>& fields = {}) const;

  std::vector<omnisphere::models::Currency>
  GetAll(bool onlyActive = true, const std::vector<std::string>& fields = {}) const;

  bool Add(const omnisphere::models::SecurityContext& ctx, const omnisphere::dtos::CreateCurrency& dto) const;
  bool Modify(const omnisphere::models::SecurityContext& ctx, const omnisphere::dtos::UpdateCurrency& dto, const std::vector<std::string>& mutationFields = {}) const;

private:
  std::shared_ptr<omnisphere::repositories::Currency> m_repository;
  std::shared_ptr<omnisphere::services::Authorization> m_authService;
};

} // namespace omnisphere::services

