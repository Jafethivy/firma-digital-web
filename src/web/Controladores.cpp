#include "web/Controladores.hpp"

#include <iostream>

#include "ErrorAplicacion.hpp"

namespace firma {

// =========================================================================== Controlador (base)

void Controlador::responder(httplib::Response& respuesta, const std::function<Json()>& accion) const {
    // Las respuestas pueden traer llaves privadas: nunca deben guardarse en caché.
    respuesta.set_header("Cache-Control", "no-store");
    try {
        Json cuerpo = accion();
        cuerpo["ok"] = true;
        respuesta.status = 200;
        respuesta.set_content(cuerpo.dump(), "application/json; charset=utf-8");
    } catch (const ErrorAplicacion& error) {
        if (!error.getDetalle().empty()) {
            std::cerr << "[" << error.getCodigo() << "] " << error.getDetalle() << '\n';
        }
        const Json cuerpo = {{"ok", false}, {"codigo", error.getCodigo()}, {"mensaje", error.what()}};
        respuesta.status = error.getEstadoHttp();
        respuesta.set_content(cuerpo.dump(), "application/json; charset=utf-8");
    } catch (const std::exception& error) {
        std::cerr << "[ERROR_INESPERADO] " << error.what() << '\n';
        const Json cuerpo = {{"ok", false},
                             {"codigo", "ERROR_INESPERADO"},
                             {"mensaje", "Ocurrió un error inesperado en el servidor. Intenta de nuevo."}};
        respuesta.status = 500;
        respuesta.set_content(cuerpo.dump(), "application/json; charset=utf-8");
    }
}

std::string Controlador::leerCampo(const httplib::Request& peticion, const std::string& nombre) const {
    if (peticion.has_file(nombre)) {
        return peticion.get_file_value(nombre).content;
    }
    return peticion.has_param(nombre) ? peticion.get_param_value(nombre) : "";
}

std::string Controlador::leerArchivo(const httplib::Request& peticion, const std::string& nombre) const {
    if (!peticion.has_file(nombre)) {
        return "";
    }
    const httplib::MultipartFormData& archivo = peticion.get_file_value(nombre);
    if (archivo.content.size() > 64 * 1024) {
        throw ErrorAplicacion(400, "ARCHIVO_GRANDE",
                              "El archivo «" + archivo.filename + "» es demasiado grande para ser una llave o un "
                              "certificado. Revisa que sea el archivo correcto.");
    }
    return archivo.content;
}

bool Controlador::leerConfirmacion(const httplib::Request& peticion) const {
    return leerCampo(peticion, "confirmar") == "1";
}

Titular Controlador::leerTitular(const httplib::Request& peticion) const {
    Titular titular;
    titular.setNombreComun(leerCampo(peticion, "nombre"));
    titular.setCorreo(leerCampo(peticion, "correo"));
    titular.setOrganizacion(leerCampo(peticion, "organizacion"));
    titular.setUnidadOrganizacional(leerCampo(peticion, "unidad"));
    titular.setLocalidad(leerCampo(peticion, "localidad"));
    titular.setEstado(leerCampo(peticion, "estado"));
    titular.setPais(leerCampo(peticion, "pais"));
    return titular;
}

Json Controlador::aJson(const Certificado& certificado) const {
    return {{"sujeto", certificado.getSujeto()},
            {"emisor", certificado.getEmisor()},
            {"numeroSerie", certificado.getNumeroSerie()},
            {"validoDesde", certificado.getValidoDesde()},
            {"validoHasta", certificado.getValidoHasta()},
            {"huellaSha256", certificado.getHuellaSHA256()},
            {"autofirmado", certificado.esAutofirmado()},
            {"titular", aJson(certificado.getTitular())}};
}

Json Controlador::aJson(const Titular& titular) const {
    return {{"nombre", titular.getNombreComun()},     {"correo", titular.getCorreo()},
            {"organizacion", titular.getOrganizacion()}, {"unidad", titular.getUnidadOrganizacional()},
            {"localidad", titular.getLocalidad()},     {"estado", titular.getEstado()},
            {"pais", titular.getPais()}};
}

Json Controlador::aJson(const ResultadoVerificacion& resultado) const {
    Json comprobaciones = Json::array();
    for (const Comprobacion& c : resultado.getComprobaciones()) {
        comprobaciones.push_back(
            {{"nombre", c.getNombre()}, {"aprobada", c.estaAprobada()}, {"explicacion", c.getExplicacion()}});
    }
    return {{"valido", resultado.esValido()}, {"resumen", resultado.getResumen()}, {"comprobaciones", comprobaciones}};
}

Json Controlador::aJson(const ResultadoGeneracion& resultado) const {
    Json archivos = Json::array();
    for (const ArchivoDescarga& archivo : resultado.getArchivos()) {
        archivos.push_back({{"nombre", archivo.getNombre()},
                            {"descripcion", archivo.getDescripcion()},
                            {"contenido", archivo.getContenido()},
                            {"secreto", archivo.esSecreto()}});
    }
    return {{"archivos", archivos},
            {"certificado", aJson(resultado.getCertificado())},
            {"regenerado", resultado.fueRegeneracion()}};
}

// =========================================================================== Administrador

ControladorAdministrador::ControladorAdministrador(ServicioCertificados& servicio, RepositorioSolicitudes& solicitudes)
    : servicio_(servicio), solicitudes_(solicitudes) {}

void ControladorAdministrador::registrarRutas(httplib::Server& servidor) {
    servidor.Get("/api/estado", [this](const httplib::Request&, httplib::Response& respuesta) {
        responder(respuesta, [this]() {
            Json estado = {{"administrador", nullptr},
                           {"usuariosConCertificado", servicio_.contarCertificadosDeUsuarioVigentes()},
                           {"totalSolicitudes", solicitudes_.contar()}};
            if (const auto admin = servicio_.getAdministradorActivo()) {
                estado["administrador"] = {{"datos", aJson(static_cast<const Titular&>(*admin))},
                                           {"creadoEn", admin->getCreadoEn()},
                                           {"certificado", aJson(Certificado(admin->getCertificadoPEM()))}};
            }
            return estado;
        });
    });

    servidor.Post("/api/admin/generar", [this](const httplib::Request& peticion, httplib::Response& respuesta) {
        responder(respuesta, [&]() {
            const ResultadoGeneracion resultado =
                servicio_.generarAdministrador(leerTitular(peticion), leerConfirmacion(peticion));
            return aJson(resultado);
        });
    });
}

// =========================================================================== Usuario

ControladorUsuario::ControladorUsuario(ServicioCertificados& servicio) : servicio_(servicio) {}

void ControladorUsuario::registrarRutas(httplib::Server& servidor) {
    servidor.Get("/api/usuarios/consultar", [this](const httplib::Request& peticion, httplib::Response& respuesta) {
        responder(respuesta, [&]() {
            Json resultado = {{"existe", false}, {"tieneCertificado", false}};
            if (const auto usuario = servicio_.buscarUsuario(leerCampo(peticion, "correo"))) {
                resultado["existe"] = true;
                resultado["tieneCertificado"] = usuario->getCertificadoVigenteId() != 0;
                resultado["nombre"] = usuario->getNombreComun();
            }
            return resultado;
        });
    });

    servidor.Post("/api/usuarios/generar", [this](const httplib::Request& peticion, httplib::Response& respuesta) {
        responder(respuesta, [&]() {
            std::string llaveAdmin = leerArchivo(peticion, "llave_admin");
            const ResultadoGeneracion resultado =
                servicio_.generarUsuario(leerTitular(peticion), llaveAdmin, leerConfirmacion(peticion));
            openssl::borrarSeguro(llaveAdmin);
            return aJson(resultado);
        });
    });
}

// =========================================================================== Solicitudes

ControladorSolicitudes::ControladorSolicitudes(ServicioSolicitudes& servicio) : servicio_(servicio) {}

Json ControladorSolicitudes::aJson(const SolicitudVerificada& verificada, bool incluirDetalle) const {
    const SolicitudEmpleo& s = verificada.getSolicitud();
    Json json = {{"id", s.getId()},
                 {"nombre", s.getNombreCompleto()},
                 {"correo", s.getCorreo()},
                 {"telefono", s.getTelefono()},
                 {"puesto", s.getPuesto()},
                 {"escolaridad", s.getEscolaridad()},
                 {"aniosExperiencia", s.getAniosExperiencia()},
                 {"motivacion", s.getMotivacion()},
                 {"fechaEnvio", s.getFechaEnvio()},
                 {"usuarioRegistrado", s.getUsuarioId() != 0},
                 {"certificadoVigenteDelUsuario", verificada.esCertificadoVigenteDelUsuario()},
                 {"certificado", Controlador::aJson(verificada.getCertificado())},
                 {"verificacionFirma", Controlador::aJson(verificada.getResultadoFirma())},
                 {"verificacionCadena", Controlador::aJson(verificada.getResultadoCadena())}};
    if (incluirDetalle) {
        json["cadenaOriginal"] = s.construirCadenaOriginal();
        json["cadenaOriginalAlFirmar"] = s.getCadenaOriginalGuardada();
        json["firmaHex"] = s.getFirmaHex();
        json["certificadoPem"] = verificada.getCertificado().getPEM();
    }
    return json;
}

void ControladorSolicitudes::registrarRutas(httplib::Server& servidor) {
    servidor.Post("/api/solicitudes", [this](const httplib::Request& peticion, httplib::Response& respuesta) {
        responder(respuesta, [&]() {
            SolicitudEmpleo solicitud;
            solicitud.setNombreCompleto(leerCampo(peticion, "nombre"));
            solicitud.setCorreo(leerCampo(peticion, "correo"));
            solicitud.setTelefono(leerCampo(peticion, "telefono"));
            solicitud.setPuesto(leerCampo(peticion, "puesto"));
            solicitud.setEscolaridad(leerCampo(peticion, "escolaridad"));
            solicitud.setMotivacion(leerCampo(peticion, "motivacion"));
            const std::string anios = leerCampo(peticion, "anios");
            try {
                solicitud.setAniosExperiencia(anios.empty() ? 0 : std::stoi(anios));
            } catch (const std::logic_error&) {
                throw ErrorAplicacion(400, "EXPERIENCIA_INVALIDA", "Los años de experiencia deben ser un número.");
            }

            std::string llave = leerArchivo(peticion, "llave_privada");
            const std::string certificado = leerArchivo(peticion, "certificado");
            const SolicitudVerificada guardada = servicio_.recibir(std::move(solicitud), llave, certificado);
            openssl::borrarSeguro(llave);
            return Json{{"solicitud", aJson(guardada, true)}};
        });
    });

    servidor.Get("/api/solicitudes", [this](const httplib::Request&, httplib::Response& respuesta) {
        responder(respuesta, [this]() {
            Json lista = Json::array();
            for (const SolicitudVerificada& verificada : servicio_.listarVerificadas()) {
                lista.push_back(aJson(verificada, false));
            }
            return Json{{"solicitudes", lista}};
        });
    });

    servidor.Get(R"(/api/solicitudes/(\d+))", [this](const httplib::Request& peticion, httplib::Response& respuesta) {
        responder(respuesta, [&]() {
            const std::int64_t id = std::stoll(peticion.matches[1].str());
            return Json{{"solicitud", aJson(servicio_.obtenerVerificada(id), true)}};
        });
    });
}

}  // namespace firma
