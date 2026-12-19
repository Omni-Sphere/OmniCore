#include "License/Services/LicenseService.hpp"
#include <OmniUtils/Base64.hpp>
#include <sodium.h>
#include <boost/json.hpp>
#include <iostream>
#include <sstream>
#include <iomanip>
#include <ctime>
#include <cstring>
#include <stdexcept>
#include <cstdlib>

namespace omnisphere::services
{
    static std::shared_ptr<LicenseService> s_sharedLicenseService;
    static std::mutex s_sharedMutex;

    namespace
    {
        void EnsureSodiumInit()
        {
            static bool initialized = []() {
                if (sodium_init() < 0)
                    throw std::runtime_error("No se pudo inicializar libsodium para OmniLicense.");
                return true;
            }();
            (void)initialized;
        }
    }

    std::shared_ptr<LicenseService> LicenseService::GetSharedInstance()
    {
        std::lock_guard<std::mutex> lock(s_sharedMutex);
        return s_sharedLicenseService;
    }

    void LicenseService::SetSharedInstance(std::shared_ptr<LicenseService> instance)
    {
        std::lock_guard<std::mutex> lock(s_sharedMutex);
        s_sharedLicenseService = std::move(instance);
    }

    // =========================================================================
    // Constructores
    // =========================================================================

    LicenseService::LicenseService(std::shared_ptr<omnisphere::data::DatabasePool> dbPool)
        : m_repository(std::make_shared<omnisphere::repositories::LicenseRepository>(std::move(dbPool)))
    {
        EnsureSodiumInit();
        std::lock_guard<std::mutex> lock(s_sharedMutex);
        if (!s_sharedLicenseService)
        {
            s_sharedLicenseService = std::shared_ptr<LicenseService>(this, [](LicenseService*){});
        }
    }

    LicenseService::LicenseService(std::shared_ptr<omnisphere::repositories::LicenseRepository> repository)
        : m_repository(std::move(repository))
    {
        EnsureSodiumInit();
        std::lock_guard<std::mutex> lock(s_sharedMutex);
        if (!s_sharedLicenseService)
        {
            s_sharedLicenseService = std::shared_ptr<LicenseService>(this, [](LicenseService*){});
        }
    }

    // =========================================================================
    // Verificación Criptográfica Ed25519 (SOLO llave pública)
    // =========================================================================

    bool LicenseService::VerifyEd25519Signature(
        const std::string& encodedPayload,
        const std::string& providedSigB64Url)
    {
        EnsureSodiumInit();
        try
        {
            std::string pkBytes = omnisphere::utils::Base64::Decode(
                omnisphere::license::OMNILICENSE_ED25519_PUBLIC_KEY_B64);
            std::string sigBytes = omnisphere::utils::Base64::DecodeUrl(providedSigB64Url);

            if (pkBytes.size() != crypto_sign_PUBLICKEYBYTES || sigBytes.size() != crypto_sign_BYTES)
                return false;

            return crypto_sign_verify_detached(
                reinterpret_cast<const unsigned char*>(sigBytes.data()),
                reinterpret_cast<const unsigned char*>(encodedPayload.data()),
                encodedPayload.size(),
                reinterpret_cast<const unsigned char*>(pkBytes.data())
            ) == 0;
        }
        catch (...)
        {
            return false;
        }
    }

    // =========================================================================
    // Parsear payload JSON
    // =========================================================================

    omnisphere::models::SystemLicense LicenseService::ParsePayload(const std::string& payloadJson)
    {
        omnisphere::models::SystemLicense lic;
        try
        {
            auto val = boost::json::parse(payloadJson);
            auto& obj = val.as_object();

            if (obj.contains("sub") && obj.at("sub").is_string())
                lic.subjectCode = obj.at("sub").as_string().c_str();
            if (obj.contains("client") && obj.at("client").is_string())
                lic.clientName = obj.at("client").as_string().c_str();
            if (obj.contains("issuer") && obj.at("issuer").is_string())
                lic.issuer = obj.at("issuer").as_string().c_str();
            if (obj.contains("iat") && obj.at("iat").is_string())
                lic.issuedAt = obj.at("iat").as_string().c_str();
            if (obj.contains("exp") && obj.at("exp").is_string())
                lic.expiresAt = obj.at("exp").as_string().c_str();
            if (obj.contains("rev") && obj.at("rev").is_int64())
                lic.revision = static_cast<int>(obj.at("rev").as_int64());

            if (obj.contains("modules") && obj.at("modules").is_array())
            {
                for (const auto& m : obj.at("modules").as_array())
                {
                    if (m.is_string())
                        lic.modules.insert(std::string(m.as_string().c_str()));
                }
            }
        }
        catch (const std::exception& ex)
        {
            throw LicenseException(std::string("Error al parsear payload de licencia: ") + ex.what());
        }
        return lic;
    }

    // =========================================================================
    // Validación de fecha
    // =========================================================================

    bool LicenseService::IsDateValid(const std::string& expiresAt)
    {
        if (expiresAt == omnisphere::license::OMNILICENSE_PERMANENT_DATE)
            return true;
        if (expiresAt.size() < 10) return false;

        std::tm exp{};
        if (std::sscanf(expiresAt.c_str(), "%d-%d-%d", &exp.tm_year, &exp.tm_mon, &exp.tm_mday) != 3)
            return false;
        exp.tm_year -= 1900;
        exp.tm_mon  -= 1;
        exp.tm_hour = 23; exp.tm_min = 59; exp.tm_sec = 59;

        std::time_t expTime = std::mktime(&exp);
        std::time_t now     = std::time(nullptr);
        return expTime > now;
    }

    int LicenseService::DaysRemaining(const std::string& expiresAt)
    {
        if (expiresAt == omnisphere::license::OMNILICENSE_PERMANENT_DATE)
            return 99999;
        if (expiresAt.size() < 10) return 0;

        std::tm exp{};
        if (std::sscanf(expiresAt.c_str(), "%d-%d-%d", &exp.tm_year, &exp.tm_mon, &exp.tm_mday) != 3)
            return 0;
        exp.tm_year -= 1900;
        exp.tm_mon  -= 1;
        exp.tm_hour = 23; exp.tm_min = 59; exp.tm_sec = 59;

        std::time_t expTime = std::mktime(&exp);
        std::time_t now     = std::time(nullptr);
        double diff = std::difftime(expTime, now);
        return diff > 0 ? static_cast<int>(diff / 86400) : 0;
    }

    std::string LicenseService::GetLicenseServerUrl()
    {
        const char* envUrl = std::getenv("OMNI_LICENSE_SERVER_URL");
        if (envUrl && *envUrl)
            return std::string(envUrl);
        return omnisphere::license::OMNILICENSE_DEFAULT_SERVER_URL;
    }

    // =========================================================================
    // Activación — ValidateAndLoad (100% compatible Offline y Online)
    // =========================================================================

    omnisphere::models::SystemLicense LicenseService::ActivateKey(
        const std::string& apiKey,
        const std::string& subscriptionKey)
    {
        if (apiKey.rfind("OMNI-", 0) != 0)
            throw LicenseException("Formato de licencia inválido. Se espera el prefijo 'OMNI-'.");

        std::string body = apiKey.substr(5);
        auto dotPos = body.rfind('.');
        if (dotPos == std::string::npos)
            throw LicenseException("Formato de licencia inválido. Falta separador de firma '.'.");

        std::string encodedPayload = body.substr(0, dotPos);
        std::string providedSig    = body.substr(dotPos + 1);

        if (!VerifyEd25519Signature(encodedPayload, providedSig))
            throw LicenseException("Firma Ed25519 inválida. La licencia no fue emitida por OmniLicense o ha sido alterada.");

        std::string payloadJson = omnisphere::utils::Base64::DecodeUrl(encodedPayload);
        omnisphere::models::SystemLicense lic = ParsePayload(payloadJson);
        lic.apiKey = apiKey;

        if (!subscriptionKey.empty())
        {
            lic.subscriptionKey = subscriptionKey;
        }
        else
        {
            std::shared_lock lock(m_mutex);
            if (!m_license.subscriptionKey.empty())
                lic.subscriptionKey = m_license.subscriptionKey;
        }

        if (!IsDateValid(lic.expiresAt))
            throw LicenseException("La licencia ha expirado el " + lic.expiresAt + ". Contacta a OmniLicense para renovar.");

        lic.code          = "ACTIVE_LICENSE";
        lic.isActive      = true;
        lic.daysRemaining = DaysRemaining(lic.expiresAt);

        if (!m_repository || !m_repository->Save(lic))
            throw LicenseException("No se pudo guardar la licencia en la base de datos (SystemLicenses).");

        {
            std::unique_lock lock(m_mutex);
            m_license = lic;
            m_loaded  = true;
        }

        std::cout << "[OmniLicense] Licencia activada. Cliente: " << lic.clientName
                  << " | Módulos: " << lic.modules.size()
                  << " | Vigencia: " << (lic.IsPermanent() ? "Permanente" : lic.expiresAt)
                  << " | Rev: " << lic.revision << std::endl;

        return lic;
    }

    // =========================================================================
    // Carga inicial desde BD (al arrancar el servidor)
    // =========================================================================

    bool LicenseService::LoadFromDatabase()
    {
        if (!m_repository) return false;
        try
        {
            auto active = m_repository->GetActive();
            if (!active.has_value())
            {
                std::cout << "[OmniLicense] No hay licencia activa en BD. Sistema en modo restringido." << std::endl;
                return false;
            }

            const auto& lic = active.value();

            if (!IsDateValid(lic.expiresAt))
            {
                std::cout << "[OmniLicense] Licencia en BD expirada el " << lic.expiresAt << ". Desactivando." << std::endl;
                m_repository->Deactivate(lic.code);
                return false;
            }

            // Re-verificar firma Ed25519 obligatoriamente para prevenir manipulación de BD
            if (lic.apiKey.rfind("OMNI-", 0) != 0)
            {
                std::cerr << "[OmniLicense] Token en BD con formato inválido. Desactivando." << std::endl;
                m_repository->Deactivate(lic.code);
                return false;
            }

            std::string body = lic.apiKey.substr(5);
            auto dotPos = body.rfind('.');
            if (dotPos == std::string::npos ||
                !VerifyEd25519Signature(body.substr(0, dotPos), body.substr(dotPos + 1)))
            {
                std::cerr << "[OmniLicense] Firma Ed25519 inválida en BD (posible alteración). Desactivando." << std::endl;
                m_repository->Deactivate(lic.code);
                return false;
            }

            // Re-parsear siempre desde el payload firmado para garantizar integridad de módulos/fechas
            std::string payloadJson = omnisphere::utils::Base64::DecodeUrl(body.substr(0, dotPos));
            omnisphere::models::SystemLicense loaded = ParsePayload(payloadJson);
            loaded.code            = lic.code;
            loaded.apiKey          = lic.apiKey;
            loaded.subscriptionKey = lic.subscriptionKey;
            loaded.isActive        = true;
            loaded.daysRemaining   = DaysRemaining(loaded.expiresAt);

            {
                std::unique_lock lock(m_mutex);
                m_license = loaded;
                m_loaded  = true;
            }

            std::cout << "[OmniLicense] Licencia cargada desde BD. Cliente: " << loaded.clientName
                      << " | Módulos activos: " << loaded.modules.size()
                      << " | Vigencia: " << (loaded.IsPermanent() ? "Permanente" : loaded.expiresAt)
                      << " | Rev: " << loaded.revision << std::endl;
            return true;
        }
        catch (const std::exception& ex)
        {
            std::cerr << "[LicenseService::LoadFromDatabase] " << ex.what() << std::endl;
            return false;
        }
    }

    // =========================================================================
    // Revocar licencia activa
    // =========================================================================

    bool LicenseService::RevokeActive()
    {
        std::unique_lock lock(m_mutex);
        std::string code = m_license.code;
        m_license = omnisphere::models::SystemLicense{};
        m_loaded  = false;

        if (m_repository && !code.empty())
            return m_repository->Deactivate(code);
        return true;
    }

    // =========================================================================
    // Consulta de módulos (O(1) — RAM)
    // =========================================================================

    bool LicenseService::IsModuleLicensed(const std::string& moduleCode) const
    {
        std::shared_lock lock(m_mutex);
        if (!m_loaded || !m_license.isActive) return false;
        return m_license.modules.count(moduleCode) > 0;
    }

    void LicenseService::RequireModule(const std::string& moduleCode) const
    {
        if (!IsModuleLicensed(moduleCode))
        {
            throw LicenseException(
                "Acceso denegado: El módulo '" + moduleCode +
                "' no está incluido en la licencia activa de OmniLicense. "
                "Contacta a tu administrador para actualizar la licencia."
            );
        }
    }

    std::optional<omnisphere::models::SystemLicense> LicenseService::GetActiveLicense() const
    {
        std::shared_lock lock(m_mutex);
        if (!m_loaded || !m_license.isActive) return std::nullopt;
        return m_license;
    }

    bool LicenseService::IsLicenseActive() const
    {
        std::shared_lock lock(m_mutex);
        return m_loaded && m_license.isActive;
    }

    bool LicenseService::IsPermanent() const
    {
        std::shared_lock lock(m_mutex);
        return m_loaded && m_license.isActive && m_license.IsPermanent();
    }

    std::string LicenseService::GetSubscriptionKey() const
    {
        std::shared_lock lock(m_mutex);
        return m_license.subscriptionKey;
    }

} // namespace omnisphere::services
