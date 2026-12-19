#include "License/Services/LicenseSyncDaemon.hpp"
#include <OmniUtils/Http/SubscriptionBroker.hpp>
#include <boost/asio.hpp>
#include <boost/asio/ssl.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>
#include <boost/beast/ssl.hpp>
#include <boost/beast/version.hpp>
#include <boost/json.hpp>
#include <chrono>
#include <iostream>
#include <stdexcept>

namespace omnisphere::services
{
    namespace beast = boost::beast;
    namespace http  = beast::http;
    namespace net   = boost::asio;
    namespace ssl   = net::ssl;
    using tcp       = net::ip::tcp;

    namespace
    {
        struct ParsedUrl
        {
            bool isHttps = true;
            std::string host;
            std::string port;
            std::string target;
        };

        ParsedUrl ParseHttpUrl(const std::string& rawUrl)
        {
            ParsedUrl out;
            std::string work = rawUrl;
            if (work.rfind("https://", 0) == 0)
            {
                out.isHttps = true;
                out.port = "443";
                work = work.substr(8);
            }
            else if (work.rfind("http://", 0) == 0)
            {
                out.isHttps = false;
                out.port = "80";
                work = work.substr(7);
            }
            else
            {
                out.isHttps = true;
                out.port = "443";
            }

            auto slashPos = work.find('/');
            std::string hostPort = (slashPos == std::string::npos) ? work : work.substr(0, slashPos);
            out.target = (slashPos == std::string::npos) ? "/" : work.substr(slashPos);

            auto colonPos = hostPort.rfind(':');
            if (colonPos != std::string::npos)
            {
                out.host = hostPort.substr(0, colonPos);
                out.port = hostPort.substr(colonPos + 1);
            }
            else
            {
                out.host = hostPort;
            }
            return out;
        }
    }

    LicenseSyncDaemon::LicenseSyncDaemon(std::shared_ptr<LicenseService> licenseService)
        : m_licenseService(std::move(licenseService))
    {
    }

    LicenseSyncDaemon::~LicenseSyncDaemon()
    {
        Stop();
    }

    std::string LicenseSyncDaemon::HttpPostJson(const std::string& url, const std::string& jsonBody)
    {
        auto parsed = ParseHttpUrl(url);
        net::io_context ioc;
        tcp::resolver resolver(ioc);
        auto const results = resolver.resolve(parsed.host, parsed.port);

        http::request<http::string_body> req{http::verb::post, parsed.target, 11};
        req.set(http::field::host, parsed.host);
        req.set(http::field::user_agent, "OmniLicenseClient/1.0");
        req.set(http::field::content_type, "application/json");
        req.body() = jsonBody;
        req.prepare_payload();

        beast::flat_buffer buffer;
        http::response<http::string_body> res;

        if (parsed.isHttps)
        {
            ssl::context ctx(ssl::context::tlsv12_client);
            ctx.set_default_verify_paths();
            beast::ssl_stream<beast::tcp_stream> stream(ioc, ctx);
            if (!SSL_set_tlsext_host_name(stream.native_handle(), parsed.host.c_str()))
                throw std::runtime_error("Error configurando SNI TLS para OmniLicenseAPI.");

            beast::get_lowest_layer(stream).expires_after(std::chrono::seconds(10));
            beast::get_lowest_layer(stream).connect(results);
            stream.handshake(ssl::stream_base::client);
            http::write(stream, req);
            http::read(stream, buffer, res);

            beast::error_code ec;
            stream.shutdown(ec);
        }
        else
        {
            beast::tcp_stream stream(ioc);
            stream.expires_after(std::chrono::seconds(10));
            stream.connect(results);
            http::write(stream, req);
            http::read(stream, buffer, res);

            beast::error_code ec;
            stream.socket().shutdown(tcp::socket::shutdown_both, ec);
        }

        return res.body();
    }

    LicenseSyncResult LicenseSyncDaemon::PerformSyncRequest(
        const std::string& subscriptionKey,
        int currentRevision)
    {
        LicenseSyncResult out;
        if (!m_licenseService || subscriptionKey.empty())
        {
            out.message = "No hay clave de suscripción configurada para sincronización online.";
            return out;
        }

        try
        {
            std::string baseUrl = LicenseService::GetLicenseServerUrl();
            if (!baseUrl.empty() && baseUrl.back() == '/')
                baseUrl.pop_back();
            std::string endpoint = baseUrl + "/api/v1/license-server/sync";

            boost::json::object reqObj;
            reqObj["subscriptionKey"] = subscriptionKey;
            reqObj["currentRevision"] = currentRevision;

            std::string rawResp = HttpPostJson(endpoint, boost::json::serialize(reqObj));
            auto parsed = boost::json::parse(rawResp);
            if (!parsed.is_object())
            {
                out.message = "Respuesta inválida desde OmniLicenseAPI.";
                return out;
            }

            const auto& obj = parsed.as_object();
            bool ok = obj.contains("success") && obj.at("success").is_bool() && obj.at("success").as_bool();
            bool revoked = obj.contains("revoked") && obj.at("revoked").is_bool() && obj.at("revoked").as_bool();

            if (revoked)
            {
                m_licenseService->RevokeActive();
                out.success = false;
                out.revoked = true;
                out.message = (obj.contains("message") && obj.at("message").is_string())
                    ? std::string(obj.at("message").as_string())
                    : "Licencia revocada por OmniLicense.";
                return out;
            }

            if (!ok)
            {
                out.message = (obj.contains("message") && obj.at("message").is_string())
                    ? std::string(obj.at("message").as_string())
                    : "No se pudo sincronizar la licencia.";
                return out;
            }

            bool upToDate = obj.contains("upToDate") && obj.at("upToDate").is_bool() && obj.at("upToDate").as_bool();
            if (upToDate && currentRevision > 0)
            {
                out.success = true;
                out.updated = false;
                out.license = m_licenseService->GetActiveLicense();
                out.message = "Licencia ya actualizada.";
                return out;
            }

            std::string apiKey = (obj.contains("apiKey") && obj.at("apiKey").is_string())
                ? std::string(obj.at("apiKey").as_string()) : "";
            if (apiKey.empty())
            {
                out.message = "OmniLicenseAPI no devolvió un token firmado.";
                return out;
            }

            auto activated = m_licenseService->ActivateKey(apiKey, subscriptionKey);
            out.success = true;
            out.updated = true;
            out.license = activated;
            out.message = "Licencia sincronizada correctamente (Rev. " + std::to_string(activated.revision) + ").";
            return out;
        }
        catch (const std::exception& ex)
        {
            out.success = false;
            out.message = std::string("Error de conexión con OmniLicenseAPI: ") + ex.what();
            return out;
        }
    }

    LicenseSyncResult LicenseSyncDaemon::ActivateWithSubscriptionKey(const std::string& subscriptionKey)
    {
        return PerformSyncRequest(subscriptionKey, 0);
    }

    LicenseSyncResult LicenseSyncDaemon::SyncNow()
    {
        if (!m_licenseService)
            return LicenseSyncResult{false, false, false, "LicenseService no disponible.", std::nullopt};

        std::string subKey = m_licenseService->GetSubscriptionKey();
        auto activeOpt = m_licenseService->GetActiveLicense();
        int currentRev = activeOpt.has_value() ? activeOpt->revision : 0;
        return PerformSyncRequest(subKey, currentRev);
    }

    void LicenseSyncDaemon::Start(int checkIntervalSeconds)
    {
        if (m_running.exchange(true)) return;
        int interval = checkIntervalSeconds > 30 ? checkIntervalSeconds : 300;

        m_worker = std::thread([this, interval]() {
            while (m_running.load())
            {
                try
                {
                    if (m_licenseService)
                    {
                        std::string subKey = m_licenseService->GetSubscriptionKey();
                        if (!subKey.empty())
                        {
                            auto activeOpt = m_licenseService->GetActiveLicense();
                            bool isPermanent = activeOpt.has_value() && activeOpt->IsPermanent();
                            bool nearExpiry  = activeOpt.has_value() && !isPermanent && activeOpt->daysRemaining <= 5;
                            int currentRev   = activeOpt.has_value() ? activeOpt->revision : 0;

                            // Sincronización automática:
                            // - Si es plan de renta a <= 5 días de vencer: fuerza verificación de renovación.
                            // - Si tiene SubscriptionKey: verifica si hay nueva revisión (ej. módulo agregado).
                            auto res = PerformSyncRequest(subKey, nearExpiry ? 0 : currentRev);
                            if (res.updated)
                            {
                                std::cout << "[LicenseSyncDaemon] " << res.message << std::endl;
                            }
                        }
                    }
                }
                catch (const std::exception& ex)
                {
                    std::cerr << "[LicenseSyncDaemon] " << ex.what() << std::endl;
                }

                for (int i = 0; i < interval && m_running.load(); ++i)
                    std::this_thread::sleep_for(std::chrono::seconds(1));
            }
        });
    }

    void LicenseSyncDaemon::Stop()
    {
        if (!m_running.exchange(false)) return;
        if (m_worker.joinable())
            m_worker.join();
    }
} // namespace omnisphere::services

