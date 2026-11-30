#pragma once

#include <functional>
#include <string>

#include "httplib.h"
#include "json.hpp"
#include "servicios/Servicios.hpp"

namespace firma {

using Json = nlohmann::json;

/**
 * Base de los controladores web. Concentra lo que todos repiten: leer campos y
 * archivos del formulario, convertir errores en mensajes JSON entendibles y
 * serializar certificados. Cada hijo solo registra sus rutas.
 */
class Controlador {
public:
    virtual ~Controlador() = default;
    virtual void registrarRutas(httplib::Server& servidor) = 0;

protected:
    /** Ejecuta la acción y responde JSON; cualquier error se convierte en {ok:false, mensaje}. */
    void responder(httplib::Response& respuesta, const std::function<Json()>& accion) const;

    std::string leerCampo(const httplib::Request& peticion, const std::string& nombre) const;
    std::string leerArchivo(const httplib::Request& peticion, const std::string& nombre) const;
    bool leerConfirmacion(const httplib::Request& peticion) const;
    Titular leerTitular(const httplib::Request& peticion) const;

    Json aJson(const Certificado& certificado) const;
    Json aJson(const Titular& titular) const;
    Json aJson(const ResultadoVerificacion& resultado) const;
    Json aJson(const ResultadoGeneracion& resultado) const;
};

/** Panel de administrador y estado general del sistema. */
class ControladorAdministrador : public Controlador {
public:
    explicit ControladorAdministrador(ServicioCertificados& servicio, RepositorioSolicitudes& solicitudes);
    void registrarRutas(httplib::Server& servidor) override;

private:
    ServicioCertificados& servicio_;
    RepositorioSolicitudes& solicitudes_;
};

/** Panel de usuario: generación de llaves y certificado firmado por el administrador. */
class ControladorUsuario : public Controlador {
public:
    explicit ControladorUsuario(ServicioCertificados& servicio);
    void registrarRutas(httplib::Server& servidor) override;

private:
    ServicioCertificados& servicio_;
};

/** Solicitudes de empleo: recepción (usuario) y revisión (administrador). */
class ControladorSolicitudes : public Controlador {
public:
    explicit ControladorSolicitudes(ServicioSolicitudes& servicio);
    void registrarRutas(httplib::Server& servidor) override;

private:
    Json aJson(const SolicitudVerificada& verificada, bool incluirDetalle) const;
    using Controlador::aJson;

    ServicioSolicitudes& servicio_;
};

}  // namespace firma
