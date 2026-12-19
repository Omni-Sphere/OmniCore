#pragma once
#include "License/Services/LicenseService.hpp"
#include <atomic>
#include <memory>
#include <string>
#include <thread>

// =============================================================================
// LicenseSyncDaemon.hpp
// Sincronización servidor-a-servidor (C++ API del cliente <-> OmniLicenseAPI).
//
// Reglas:
//   1. Activación Online: la API del cliente envía SubscriptionKey a OmniLicenseAPI,
//      valida la firma Ed25519 y guarda el token en "SystemLicenses".
//   2. Sincronización Automática de Módulos: consulta periódica ligera si existe
//      SubscriptionKey para aplicar cambios de módulos (revision > actual) en caliente.
//   3. Renovación de Planes de Renta (<= 5 días): si expiresAt != "2099-12-31" y
//      daysRemaining <= 5, consulta OmniLicenseAPI para sincronizar renovación.
//      Si es Permanente ("2099-12-31"), omite el chequeo de vencimiento.
// =============================================================================

namespace omnisphere::services
{
    struct LicenseSyncResult
    {
        bool success = false;
        bool updated = false;
        bool revoked = false;
        std::string message;
        std::optional<omnisphere::models::SystemLicense> license;
    };

    class LicenseSyncDaemon
    {
    public:
        explicit LicenseSyncDaemon(std::shared_ptr<LicenseService> licenseService);
        ~LicenseSyncDaemon();

        /// Inicia el hilo en segundo plano de sincronización automática.
        void Start(int checkIntervalSeconds = 300);

        /// Detiene el hilo en segundo plano.
        void Stop();

        /// Activa por primera vez (o reemplaza) usando SubscriptionKey contra OmniLicenseAPI.
        LicenseSyncResult ActivateWithSubscriptionKey(const std::string& subscriptionKey);

        /// Fuerza una sincronización inmediata usando la SubscriptionKey almacenada.
        LicenseSyncResult SyncNow();

    private:
        std::shared_ptr<LicenseService> m_licenseService;
        std::atomic<bool> m_running{false};
        std::thread m_worker;

        static std::string HttpPostJson(const std::string& url, const std::string& jsonBody);
        LicenseSyncResult PerformSyncRequest(const std::string& subscriptionKey, int currentRevision);
    };
} // namespace omnisphere::services

