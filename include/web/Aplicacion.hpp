#pragma once

#include <memory>
#include <string>
#include <vector>

#include "datos/Repositorios.hpp"
#include "httplib.h"
#include "servicios/Servicios.hpp"
#include "web/Controladores.hpp"

namespace firma {

/** Une todas las piezas: base de datos, repositorios, servicios, controladores y servidor HTTP. */
class Aplicacion {
public:
    Aplicacion(const std::string& rutaBaseDatos, const std::string& rutaEsquema, const std::string& carpetaPublica);

    /** Bloquea el hilo atendiendo peticiones hasta que se detenga el servidor. */
    void iniciar(const std::string& host, int puerto);

private:
    BaseDatos baseDatos_;
    RepositorioCertificados certificados_;
    RepositorioAdministradores administradores_;
    RepositorioUsuarios usuarios_;
    RepositorioSolicitudes solicitudes_;
    ServicioCertificados servicioCertificados_;
    ServicioSolicitudes servicioSolicitudes_;
    std::vector<std::unique_ptr<Controlador>> controladores_;
    httplib::Server servidor_;
};

}  // namespace firma
