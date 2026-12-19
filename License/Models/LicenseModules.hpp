#pragma once
#include <string>
#include <vector>

// =============================================================================
// LicenseModules.hpp
// Códigos de módulo para el sistema de licenciamiento agnóstico OmniLicense.
// Cada constante representa una capacidad del sistema que puede habilitarse
// o deshabilitarse mediante una licencia firmada con Ed25519.
// =============================================================================

namespace omnisphere::license
{
    // -------------------------------------------------------------------------
    // Módulos de Pasarela de Pago
    // -------------------------------------------------------------------------

    /// Stripe Multi-Currency Checkout — Sesiones, PaymentIntents, SPEI/CLABE
    constexpr const char* MODULE_STRIPE         = "MODULE_STRIPE";

    /// MercadoPago — Pasarela de pago con tarjeta y billetera digital
    constexpr const char* MODULE_MERCADOPAGO    = "MODULE_MERCADOPAGO";

    /// OpenPay BBVA — Pasarela de pago con tarjetas y tiendas Paynet
    constexpr const char* MODULE_OPENPAY        = "MODULE_OPENPAY";

    // -------------------------------------------------------------------------
    // Módulos de Integraciones Externas
    // -------------------------------------------------------------------------

    /// Ticketmaster Discovery API v2 — Sincronización de eventos y recintos
    constexpr const char* MODULE_TICKETMASTER   = "MODULE_TICKETMASTER";

    /// WhatsApp Meta Cloud API — Envío de mensajes, plantillas, webhooks y ATC
    constexpr const char* MODULE_WHATSAPP       = "MODULE_WHATSAPP";

    // -------------------------------------------------------------------------
    // Módulos de Analítica, Atención y Comunicación Interna
    // -------------------------------------------------------------------------

    /// Dashboard de Analítica Avanzada — Métricas, reportes e insights
    constexpr const char* MODULE_ANALYTICS      = "MODULE_ANALYTICS";

    /// Centro de Ayuda (FAQs) y Buzón de Sugerencias / Feedback
    constexpr const char* MODULE_FEEDBACK_FAQ   = "MODULE_FEEDBACK_FAQ";

    /// Motor de Notificaciones Internas en Tiempo Real y Plantillas
    constexpr const char* MODULE_CUSTOM_NOTIF   = "MODULE_CUSTOM_NOTIF";

    /// Planes, Promociones y Membresías de clientes frecuentes
    constexpr const char* MODULE_MEMBERSHIPS    = "MODULE_MEMBERSHIPS";

    /// Chat Interno en Tiempo Real entre usuarios administrativos
    constexpr const char* MODULE_INTERNAL_CHAT  = "MODULE_INTERNAL_CHAT";

    // -------------------------------------------------------------------------
    // Reservado para uso futuro (retirado de AllModules en esta plataforma)
    // -------------------------------------------------------------------------

    /// Generación de Boletos y Código QR Dinámico para abordaje (conservado para futuro uso)
    constexpr const char* MODULE_QR             = "MODULE_QR";

    // -------------------------------------------------------------------------
    // Helper: lista de todos los módulos activos disponibles para licenciamiento
    // -------------------------------------------------------------------------
    inline std::vector<std::string> AllModules()
    {
        return {
            MODULE_STRIPE,
            MODULE_MERCADOPAGO,
            MODULE_OPENPAY,
            MODULE_TICKETMASTER,
            MODULE_WHATSAPP,
            MODULE_ANALYTICS,
            MODULE_FEEDBACK_FAQ,
            MODULE_CUSTOM_NOTIF,
            MODULE_MEMBERSHIPS,
            MODULE_INTERNAL_CHAT
        };
    }

} // namespace omnisphere::license
