#pragma once
#include <string>
#include <vector>
#include <memory>
#include <optional>
#include <stdexcept>
#include <atomic>
#include <shared_mutex>
#include "License/Models/SystemLicense.hpp"
#include "License/Models/LicenseModules.hpp"
#include "License/Models/LicenseAuthorityKey.hpp"
#include "License/Repositories/LicenseRepository.hpp"
#include <OmniData/DatabasePool.hpp>

// =============================================================================
// LicenseService.hpp
// Motor de licenciamiento agnóstico OmniLicense (Firma Asimétrica Ed25519).
//
// Formato de Token Firmado:
//   OMNI-<Base64URL(payload_json)>.<Base64URL(Ed25519_sig_64bytes)>
//
// Payload JSON:
//   {"sub":"CLI1","client":"Acme","issuer":"OmniLicense","iat":"2026-12-18",
//    "exp":"2099-12-31","rev":1,"modules":["MODULE_WHATSAPP","MODULE_STRIPE"]}
//
// Seguridad:
//   - Las plataformas cliente SOLO poseen la llave pública Ed25519 (verificación).
//   - Solo OmniLicenseAPI posee la llave privada Ed25519 (firma).
//   - Validación O(1) en memoria RAM; persistencia en "SystemLicenses".
// =============================================================================

namespace omnisphere::services
{
    /// Excepción lanzada cuando un módulo no está licenciado o la key es inválida.
    class LicenseException : public std::runtime_error
    {
    public:
        explicit LicenseException(const std::string& message)
            : std::runtime_error(message) {}
    };

    /// Parámetros para generar una nueva licencia firmada con Ed25519
    struct LicenseParams
    {
        std::string subjectCode;
        std::string clientName;
        std::string issuer = omnisphere::license::OMNILICENSE_ISSUER;
        std::string issuedAt;           // "YYYY-MM-DD" — vacío = hoy
        std::string expiresAt;          // "YYYY-MM-DD" ("2099-12-31" = Permanente)
        int revision = 1;
        std::vector<std::string> modules;
    };

    class LicenseService
    {
    public:
        explicit LicenseService(std::shared_ptr<omnisphere::data::DatabasePool> dbPool);
        explicit LicenseService(std::shared_ptr<omnisphere::repositories::LicenseRepository> repository);
        ~LicenseService() = default;

        // -----------------------------------------------------------------------
        // Instancia Compartida Global (para reactividad en todo el proceso)
        // -----------------------------------------------------------------------
        static std::shared_ptr<LicenseService> GetSharedInstance();
        static void SetSharedInstance(std::shared_ptr<LicenseService> instance);

        // -----------------------------------------------------------------------
        // Generación (solo disponible cuando se provee la llave privada Ed25519)
        // -----------------------------------------------------------------------

        /// Genera una nueva licencia firmada con Ed25519 usando una llave privada Base64 (64 bytes).
        static std::string GenerateKey(const LicenseParams& params, const std::string& ed25519PrivateKeyB64);

        /// Genera un nuevo par de llaves Ed25519 {publicKeyB64, privateKeyB64}.
        static std::pair<std::string, std::string> GenerateEd25519Keypair();

        /// Genera una SubscriptionKey aleatoria para un cliente (OLIC-XXXX-XXXX-XXXX-XXXX).
        static std::string GenerateSubscriptionKey();

        /// Verifica una firma Ed25519 de un token OMNI-... contra la llave pública compilada.
        static bool VerifyEd25519Signature(const std::string& encodedPayload, const std::string& providedSigB64Url);

        // -----------------------------------------------------------------------
        // Activación y validación (Online y Offline)
        // -----------------------------------------------------------------------

        /// Valida firma Ed25519 y expiración de un token OMNI-..., carga módulos en RAM y persiste en BD.
        /// Funciona 100% offline. Opcionalmente guarda también la SubscriptionKey para futuras sincronizaciones.
        omnisphere::models::SystemLicense ActivateKey(
            const std::string& apiKey,
            const std::string& subscriptionKey = "");

        /// Carga la licencia activa desde la BD al arrancar el servidor.
        /// Si la key guardada ya expiró, la desactiva automáticamente.
        bool LoadFromDatabase();

        /// Revoca la licencia activa — todos los módulos quedan bloqueados.
        bool RevokeActive();

        // -----------------------------------------------------------------------
        // Consulta de estado (O(1) — RAM, sin BD)
        // -----------------------------------------------------------------------

        /// true si el módulo está incluido en la licencia activa y vigente.
        bool IsModuleLicensed(const std::string& moduleCode) const;

        /// Igual que IsModuleLicensed pero lanza LicenseException automáticamente.
        void RequireModule(const std::string& moduleCode) const;

        /// Devuelve la licencia activa en memoria (copia thread-safe).
        std::optional<omnisphere::models::SystemLicense> GetActiveLicense() const;

        /// true si hay alguna licencia activa y no expirada cargada en RAM.
        bool IsLicenseActive() const;

        /// true si la licencia activa es permanente (expiresAt == "2099-12-31").
        bool IsPermanent() const;

        /// Devuelve la SubscriptionKey guardada (si existe) para sincronización online.
        std::string GetSubscriptionKey() const;

        /// Devuelve la URL efectiva de OmniLicenseAPI (OMNI_LICENSE_SERVER_URL o default DNS).
        static std::string GetLicenseServerUrl();

    private:
        std::shared_ptr<omnisphere::repositories::LicenseRepository> m_repository;
        mutable std::shared_mutex m_mutex;
        omnisphere::models::SystemLicense m_license;
        bool m_loaded = false;

        /// Parsea el payload JSON y rellena un SystemLicense (sin validar firma)
        static omnisphere::models::SystemLicense ParsePayload(const std::string& payloadJson);

        /// Verifica que la fecha de expiración sea posterior a hoy
        static bool IsDateValid(const std::string& expiresAt);

        /// Calcula días restantes desde hoy hasta expiresAt
        static int DaysRemaining(const std::string& expiresAt);
    };

} // namespace omnisphere::services
