#pragma once

#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <OmniData/DataMapper.hpp>
#include <OmniData/DataTable.hpp>

#include "Authorization/AuthGuard.hpp"
#include "Authorization/Authorization.hpp"
#include "Authorization/Models/SecurityContext.hpp"
#include "Base/Pagination.hpp"

namespace omnisphere::services
{
    /**
     * @brief Plantilla base estandarizada para servicios de dominio en OmniSphere
     *        (OmniERP, OmniRestaurant, OmniPOS, OmniRoute, OmniCore).
     *
     * Provee:
     *  - Autorización opcional integrada con AuthGuard (PerformAuthorization).
     *  - Selección dinámica de columnas (fields / mutationFields) para consultas GraphQL.
     *  - Mapeo reflexivo automático con OmniData::DataMapper (cero HasColumn manual).
     *  - Paginación Relay basada en cursor (CursorPage / PaginationArgs).
     *  - Hooks virtuales de ciclo de vida (OnBefore/OnAfter) para reglas de negocio.
     *
     * Requisitos esperados en TRepository:
     *  - bool Create(const TCreateDTO&, const std::vector<std::string>&) const
     *  - bool Update(const TUpdateDTO&, const std::vector<std::string>&) const
     *  - bool Delete(const std::string& code) const
     *  - DataTable ReadAll(const std::vector<std::string>&) const
     *  - DataTable Search(const TFilterDTO&, const std::vector<std::string>&) const
     *  - DataTable GetByEntry(int entry, const std::vector<std::string>&) const
     *  - DataTable GetByCode(const std::string& code, const std::vector<std::string>&) const
     *  - DataTableCursorPage GetPage(std::optional<int> afterEntry, int limit, const std::vector<std::string>&) const
     */
    template <
        typename TRepository,
        typename TModel,
        typename TCreateDTO,
        typename TUpdateDTO,
        typename TFilterDTO
    >
    class BaseService
    {
    protected:
        std::shared_ptr<TRepository> m_repo;
        std::shared_ptr<omnisphere::services::Authorization> m_authService;
        std::string m_moduleName;

        void EnsureRepository() const
        {
            if (!m_repo)
            {
                throw std::runtime_error(
                    "BaseService[" + (m_moduleName.empty() ? std::string("Unknown") : m_moduleName) +
                    "]: Repository instance is null."
                );
            }
        }

        std::string BuildPermission(const std::string& action) const
        {
            if (m_moduleName.empty() || action.empty())
            {
                return {};
            }
            return m_moduleName + "." + action;
        }

        void Authorize(
            const omnisphere::models::SecurityContext& ctx,
            const std::string& action,
            const std::string& resourceCode = ""
        ) const
        {
            if (!m_authService) return;
            const std::string permission = BuildPermission(action);
            if (permission.empty()) return;

            omnisphere::core::PerformAuthorization(
                m_authService,
                ctx,
                m_moduleName,
                permission,
                resourceCode
            );
        }

        // --- Hooks virtuales de validación y reglas de negocio ---
        virtual void OnBeforeCreate(
            const omnisphere::models::SecurityContext& /*ctx*/,
            const TCreateDTO& /*input*/
        ) const {}

        virtual void OnAfterCreate(
            const omnisphere::models::SecurityContext& /*ctx*/,
            const TCreateDTO& /*input*/
        ) const {}

        virtual void OnBeforeUpdate(
            const omnisphere::models::SecurityContext& /*ctx*/,
            const TUpdateDTO& /*input*/
        ) const {}

        virtual void OnAfterUpdate(
            const omnisphere::models::SecurityContext& /*ctx*/,
            const TUpdateDTO& /*input*/
        ) const {}

        virtual void OnBeforeDelete(
            const omnisphere::models::SecurityContext& /*ctx*/,
            const std::string& /*code*/
        ) const {}

        virtual void OnAfterDelete(
            const omnisphere::models::SecurityContext& /*ctx*/,
            const std::string& /*code*/
        ) const {}

    public:
        explicit BaseService(
            std::shared_ptr<TRepository> repo,
            std::shared_ptr<omnisphere::services::Authorization> authService = nullptr,
            std::string moduleName = ""
        )
            : m_repo(std::move(repo))
            , m_authService(std::move(authService))
            , m_moduleName(std::move(moduleName))
        {
        }

        virtual ~BaseService() = default;

        std::shared_ptr<TRepository> GetRepository() const
        {
            return m_repo;
        }

        const std::string& GetModuleName() const
        {
            return m_moduleName;
        }

        // --- Operaciones de Escritura (Mutaciones) ---

        virtual bool Create(
            const omnisphere::models::SecurityContext& ctx,
            const TCreateDTO& input,
            const std::vector<std::string>& mutationFields = {}
        ) const
        {
            EnsureRepository();
            Authorize(ctx, "CREATE");
            OnBeforeCreate(ctx, input);

            bool ok = false;
            if constexpr (requires { m_repo->Create(input, mutationFields); })
            {
                ok = m_repo->Create(input, mutationFields);
            }
            else
            {
                ok = m_repo->Create(input);
            }
            if (ok)
            {
                OnAfterCreate(ctx, input);
            }
            return ok;
        }

        virtual bool Update(
            const omnisphere::models::SecurityContext& ctx,
            const TUpdateDTO& input,
            const std::vector<std::string>& mutationFields = {}
        ) const
        {
            EnsureRepository();
            Authorize(ctx, "UPDATE");
            OnBeforeUpdate(ctx, input);

            bool ok = false;
            if constexpr (requires { m_repo->Update(input, mutationFields); })
            {
                ok = m_repo->Update(input, mutationFields);
            }
            else
            {
                ok = m_repo->Update(input);
            }
            if (ok)
            {
                OnAfterUpdate(ctx, input);
            }
            return ok;
        }

        virtual bool Delete(
            const omnisphere::models::SecurityContext& ctx,
            const std::string& code
        ) const
        {
            EnsureRepository();
            Authorize(ctx, "DELETE", code);
            OnBeforeDelete(ctx, code);

            bool ok = false;
            if constexpr (requires { m_repo->Delete(code); })
            {
                ok = m_repo->Delete(code);
            }
            else
            {
                throw std::runtime_error("BaseService[" + m_moduleName + "]: Repository does not implement Delete(code).");
            }
            if (ok)
            {
                OnAfterDelete(ctx, code);
            }
            return ok;
        }

        // --- Operaciones de Lectura (DataTable crudo para resolvers dinámicos) ---

        virtual omnisphere::types::DataTable ReadAll(
            const omnisphere::models::SecurityContext& ctx,
            const std::vector<std::string>& fields = {}
        ) const
        {
            EnsureRepository();
            Authorize(ctx, "READ");
            if constexpr (requires { m_repo->ReadAll(fields); })
            {
                return m_repo->ReadAll(fields);
            }
            else if constexpr (requires { m_repo->GetAll(fields); })
            {
                return m_repo->GetAll(fields);
            }
            else if constexpr (requires { m_repo->Search(fields, TFilterDTO{}); })
            {
                return m_repo->Search(fields, TFilterDTO{});
            }
            else
            {
                return m_repo->Search(TFilterDTO{}, fields);
            }
        }

        virtual omnisphere::types::DataTable Search(
            const omnisphere::models::SecurityContext& ctx,
            const TFilterDTO& filter,
            const std::vector<std::string>& fields = {}
        ) const
        {
            EnsureRepository();
            Authorize(ctx, "READ");
            if constexpr (requires { m_repo->Search(filter, fields); })
            {
                return m_repo->Search(filter, fields);
            }
            else if constexpr (requires { m_repo->Read(filter, fields); })
            {
                return m_repo->Read(filter, fields);
            }
            else if constexpr (requires { m_repo->Search(fields, filter); })
            {
                return m_repo->Search(fields, filter);
            }
            else
            {
                return ReadAll(ctx, fields);
            }
        }

        virtual omnisphere::types::DataTableCursorPage GetPage(
            const omnisphere::models::SecurityContext& ctx,
            const omnisphere::types::PaginationArgs& pagination,
            const std::vector<std::string>& fields = {}
        ) const
        {
            EnsureRepository();
            Authorize(ctx, "READ");
            if constexpr (requires { m_repo->GetPage(pagination.afterEntry, pagination.limit, fields); })
            {
                return m_repo->GetPage(pagination.afterEntry, pagination.limit, fields);
            }
            else if constexpr (requires { m_repo->GetPage(pagination.afterEntry, pagination.limit); })
            {
                auto legacyPage = m_repo->GetPage(pagination.afterEntry, pagination.limit);
                omnisphere::types::DataTableCursorPage page;
                page.dataTable = std::move(legacyPage.dataTable);
                page.nextCursor = legacyPage.nextCursor;
                page.hasPreviousPage = legacyPage.hasPreviousPage;
                page.hasNextPage = legacyPage.nextCursor.has_value();
                page.totalCount = legacyPage.totalCount;
                return page;
            }
            else
            {
                omnisphere::types::DataTableCursorPage page;
                page.dataTable = ReadAll(ctx, fields);
                page.totalCount = static_cast<int>(page.dataTable.RowsCount());
                return page;
            }
        }

        // --- Operaciones de Lectura Tipadas (Mapeo Reflexivo vía OmniData::DataMapper) ---

        virtual std::vector<TModel> GetModels(
            const omnisphere::models::SecurityContext& ctx,
            const std::vector<std::string>& fields = {}
        ) const
        {
            const auto dt = ReadAll(ctx, fields);
            return omnisphere::types::DataTableToModels<TModel>(dt);
        }

        virtual std::vector<TModel> SearchModels(
            const omnisphere::models::SecurityContext& ctx,
            const TFilterDTO& filter,
            const std::vector<std::string>& fields = {}
        ) const
        {
            const auto dt = Search(ctx, filter, fields);
            return omnisphere::types::DataTableToModels<TModel>(dt);
        }

        virtual std::optional<TModel> GetModelByEntry(
            const omnisphere::models::SecurityContext& ctx,
            int entry,
            const std::vector<std::string>& fields = {}
        ) const
        {
            EnsureRepository();
            Authorize(ctx, "READ", std::to_string(entry));

            if constexpr (requires { m_repo->GetByEntry(entry, fields); })
            {
                const auto dt = m_repo->GetByEntry(entry, fields);
                if (dt.RowsCount() == 0)
                {
                    return std::nullopt;
                }
                return omnisphere::types::FromDataRow<TModel>(dt[0]);
            }
            else
            {
                throw std::runtime_error("BaseService[" + m_moduleName + "]: Repository does not implement GetByEntry(entry, fields).");
            }
        }

        virtual std::optional<TModel> GetModelByCode(
            const omnisphere::models::SecurityContext& ctx,
            const std::string& code,
            const std::vector<std::string>& fields = {}
        ) const
        {
            EnsureRepository();
            Authorize(ctx, "READ", code);

            if constexpr (requires { m_repo->GetByCode(code, fields); })
            {
                const auto dt = m_repo->GetByCode(code, fields);
                if (dt.RowsCount() == 0)
                {
                    return std::nullopt;
                }
                return omnisphere::types::FromDataRow<TModel>(dt[0]);
            }
            else
            {
                throw std::runtime_error("BaseService[" + m_moduleName + "]: Repository does not implement GetByCode(code, fields).");
            }
        }

        virtual omnisphere::types::CursorPage<std::vector<TModel>> GetModelPage(
            const omnisphere::models::SecurityContext& ctx,
            const omnisphere::types::PaginationArgs& pagination,
            const std::vector<std::string>& fields = {}
        ) const
        {
            const auto rawPage = GetPage(ctx, pagination, fields);

            omnisphere::types::CursorPage<std::vector<TModel>> result;
            result.dataTable = omnisphere::types::DataTableToModels<TModel>(rawPage.dataTable);
            result.nextCursor = rawPage.nextCursor;
            result.prevCursor = rawPage.prevCursor;
            result.hasNextPage = rawPage.hasNextPage;
            result.hasPreviousPage = rawPage.hasPreviousPage;
            result.totalCount = rawPage.totalCount;
            return result;
        }
    };
} // namespace omnisphere::services
