#pragma once
#include <string>

// =============================================================================
// LicenseAuthorityKey.hpp
// Llave pública Ed25519 oficial de OmniLicense (32 bytes en Base64).
//
// SEGURIDAD:
//   - Esta llave SOLO permite VERIFICAR firmas generadas por OmniLicenseAPI.
//   - Es matemáticamente imposible generar o modificar una licencia con ella.
//   - La llave privada (64 bytes) vive EXCLUSIVAMENTE en OmniLicenseAPI.
// =============================================================================

namespace omnisphere::license
{
    /// Llave pública Ed25519 (32 bytes codificados en Base64 estándar)
    constexpr const char* OMNILICENSE_ED25519_PUBLIC_KEY_B64 =
        "EadSl9GlIGBkF6O7pJgLEiku2Ccp0MdSplTiKZTYK4U=";

    /// Emisor canónico de todas las licencias emitidas por OmniLicense
    constexpr const char* OMNILICENSE_ISSUER = "OmniLicense";

    /// Fecha canónica que representa una licencia Permanente (sin bandera extra en BD)
    constexpr const char* OMNILICENSE_PERMANENT_DATE = "2099-12-31";

    /// URL DNS por defecto del servidor central OmniLicenseAPI (sobreescribible con OMNI_LICENSE_SERVER_URL)
    constexpr const char* OMNILICENSE_DEFAULT_SERVER_URL = "https://license.omnisphere.hopto.org";
}

