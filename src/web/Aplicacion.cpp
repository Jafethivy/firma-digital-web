#include "web/Aplicacion.hpp"

#include <fstream>
#include <iostream>
#include <sstream>

#include "ErrorAplicacion.hpp"

namespace firma {

namespace {

std::string leerArchivoTexto(const std::string& ruta) {
    std::ifstream archivo(ruta);
    if (!archivo) {
        throw ErrorAplicacion(500, "SIN_ESQUEMA", "No se encontró el script SQL en " + ruta);
    }
    std::stringstream contenido;
    contenido << archivo.rdbuf();
    return contenido.str();
}

}  // namespace

Aplicacion::Aplicacion(const std::string& rutaBaseDatos, const std::string& rutaEsquema,
                       const std::string& carpetaPublica)
    : baseDatos_(rutaBaseDatos),
      certificados_(baseDatos_),
      administradores_(baseDatos_),
      usuarios_(baseDatos_),
      solicitudes_(baseDatos_),
      servicioCertificados_(baseDatos_, certificados_, administradores_, usuarios_),
      servicioSolicitudes_(baseDatos_, solicitudes_, certificados_, administradores_, usuarios_) {
    // El mismo script que se entrega (sql/esquema.sql) es el que crea las tablas.
    baseDatos_.ejecutarScript(leerArchivoTexto(rutaEsquema));

    controladores_.push_back(std::make_unique<ControladorAdministrador>(servicioCertificados_, solicitudes_));
    controladores_.push_back(std::make_unique<ControladorUsuario>(servicioCertificados_));
    controladores_.push_back(std::make_unique<ControladorSolicitudes>(servicioSolicitudes_));
    for (const auto& controlador : controladores_) {
        controlador->registrarRutas(servidor_);
    }

    servidor_.set_payload_max_length(1024 * 1024);
    if (!servidor_.set_mount_point("/", carpetaPublica)) {
        throw ErrorAplicacion(500, "SIN_INTERFAZ", "No se encontró la carpeta de la interfaz: " + carpetaPublica);
    }
}

void Aplicacion::iniciar(const std::string& host, int puerto) {
    std::cout << "Sistema de firma digital escuchando en http://" << (host == "0.0.0.0" ? "localhost" : host)
              << ":" << puerto << std::endl;
    if (!servidor_.listen(host, puerto)) {
        throw ErrorAplicacion(500, "PUERTO_OCUPADO",
                              "No se pudo abrir el puerto " + std::to_string(puerto) + ". ¿Ya está en uso?");
    }
}

}  // namespace firma
