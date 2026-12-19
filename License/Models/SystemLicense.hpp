#pragma once
#include <string>
#include <unordered_set>
#include <vector>
#include "License/Models/LicenseAuthorityKey.hpp"

// =============================================================================
// SystemLicense.hpp
// Modelo de datos para una licencia firmada con Ed25519 (OmniLicense).
// =============================================================================

namespace omnisphere::models
{
    /// Representa una licencia activa decodificada desde un token firmado OMNI-...
    struct SystemLicense
    {
        /// Código único de la licencia en BD local (ej. "ACTIVE_LICENSE")
        std::string code;

        /// Código de cliente emitido por OmniLicenseAPI (ej. "CLI1")
        std::string subjectCode;

        /// Token firmado completo: OMNI-<Base64URL_payload>.<Base64URL_ed25519_sig>
        std::string apiKey;

        /// Clave de suscripción aleatoria del cliente para sincronización online (en RAM texto claro, en BD Base64)
        std::string subscriptionKey;

        /// Nombre del cliente/organización licenciado
        std::string clientName;

        /// Emisor de la licencia ("OmniLicense")
        std::string issuer = omnisphere::license::OMNILICENSE_ISSUER;

        /// Fecha de emisión en formato ISO "YYYY-MM-DD"
        std::string issuedAt;

        /// Fecha de expiración en formato ISO "YYYY-MM-DD" ("2099-12-31" = Permanente)
        std::string expiresAt;

        /// Número de revisión incremental emitido por OmniLicenseAPI
        int revision = 1;

        /// Conjunto de códigos de módulo activos (lookup O(1))
        std::unordered_set<std::string> modules;

        /// true si la licencia está activa y no ha expirado
        bool isActive = false;

        /// Días restantes de vigencia (calculado al momento de la carga)
        int daysRemaining = 0;

        /// Evalúa dinámicamente si la licencia es permanente (sin columna extra en BD)
        bool IsPermanent() const
        {
            return expiresAt == omnisphere::license::OMNILICENSE_PERMANENT_DATE;
        }

        /// Convierte los módulos activos a vector para serialización
        std::vector<std::string> GetModuleList() const
        {
            return std::vector<std::string>(modules.begin(), modules.end());
        }

        /// Verifica si un módulo específico está licenciado
        bool HasModule(const std::string& moduleCode) const
        {
            return modules.count(moduleCode) > 0;
        }
    };

} // namespace omnisphere::models
