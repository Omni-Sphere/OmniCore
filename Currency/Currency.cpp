#include "Currency/Currency.hpp"
#include "Authorization/AuthGuard.hpp"
#include <OmniData/DataMapper.hpp>

namespace omnisphere::services {

Currency::Currency(std::shared_ptr<omnisphere::data::DatabasePool> dbPool,
                   std::shared_ptr<omnisphere::services::Authorization> authService)
    : m_repository(std::make_shared<omnisphere::repositories::Currency>(dbPool)),
      m_authService(authService ? std::move(authService) : std::make_shared<omnisphere::services::Authorization>(dbPool)) {}

Currency::~Currency() = default;

std::optional<omnisphere::models::Currency>
Currency::GetOptional(const omnisphere::dtos::GetCurrency& filter, const std::vector<std::string>& fields) const {
  if (!m_repository) return std::nullopt;
  auto dt = m_repository->Read(filter, fields);
  if (dt.IsEmpty()) return std::nullopt;
  return omnisphere::types::FromDataRow<omnisphere::models::Currency>(dt[0]);
}

std::vector<omnisphere::models::Currency>
Currency::GetAll(bool onlyActive, const std::vector<std::string>& fields) const {
  if (!m_repository) return {};
  auto dt = m_repository->ReadAll(onlyActive, fields);
  if (dt.IsEmpty()) return {};
  return omnisphere::types::DataTableToModels<omnisphere::models::Currency>(dt);
}

bool Currency::Add(const omnisphere::models::SecurityContext& ctx, const omnisphere::dtos::CreateCurrency& dto) const {
  AUTHORIZE(ctx, "MOD_SETTINGS", "CORE_CONFIG_UPDATE");
  if (!m_repository) return false;
  return m_repository->Create(dto);
}

bool Currency::Modify(const omnisphere::models::SecurityContext& ctx, const omnisphere::dtos::UpdateCurrency& dto, const std::vector<std::string>& mutationFields) const {
  AUTHORIZE(ctx, "MOD_SETTINGS", "CORE_CONFIG_UPDATE");
  if (!m_repository) return false;
  return m_repository->Update(dto, mutationFields);
}

} // namespace omnisphere::services

