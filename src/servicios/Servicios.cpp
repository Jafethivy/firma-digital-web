#include "servicios/Servicios.hpp"

#include <ctime>

#include "ErrorAplicacion.hpp"
#include "firma/FirmaElectronicaAdmin.hpp"
#include "firma/FirmaElectronicaUsuario.hpp"

namespace firma {

namespace {

std::string fechaHoraLocal() {
    const std::time_t ahora = std::time(nullptr);
    std::tm local{};
    localtime_r(&ahora, &local);
    char buffer[32];
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%S", &local);
    return buffer;
}

}  // namespace

// --------------------------------------------------------------------------- ArchivoDescarga

ArchivoDescarga::ArchivoDescarga(std::string nombre, std::string descripcion, std::string contenido,
                                 bool esSecreto)
    : nombre_(std::move(nombre)),
      descripcion_(std::move(descripcion)),
      contenido_(std::move(contenido)),
      esSecreto_(esSecreto) {}

ArchivoDescarga::~ArchivoDescarga() {
    if (esSecreto_) {
        openssl::borrarSeguro(contenido_);
    }
}

// --------------------------------------------------------------------------- ResultadoGeneracion

ResultadoGeneracion::ResultadoGeneracion(const FirmaElectronica& firma, bool fueRegeneracion)
    : certificado_(firma.getCertificado()), fueRegeneracion_(fueRegeneracion) {
    const std::string prefijo = firma.getPrefijoArchivos();
    archivos_.emplace_back(prefijo + "_llave_privada.pem",
                           "Llave privada: guárdala en un lugar seguro y no la compartas.",
                           firma.getLlavePrivadaPEM(), true);
    archivos_.emplace_back(prefijo + "_llave_publica.pem", "Llave pública: se puede compartir.",
                           firma.getLlavePublicaPEM(), false);
    archivos_.emplace_back(prefijo + "_certificado.crt", "Certificado X.509 (vigencia de 5 años).",
                           firma.getCertificadoPEM(), false);
}

// --------------------------------------------------------------------------- ServicioCertificados

ServicioCertificados::ServicioCertificados(BaseDatos& baseDatos, RepositorioCertificados& certificados,
                                           RepositorioAdministradores& administradores,
                                           RepositorioUsuarios& usuarios)
    : baseDatos_(baseDatos), certificados_(certificados), administradores_(administradores), usuarios_(usuarios) {}

std::optional<Administrador> ServicioCertificados::getAdministradorActivo() const {
    return administradores_.obtenerActivo();
}

std::optional<Usuario> ServicioCertificados::buscarUsuario(const std::string& correo) const {
    Titular normalizador;
    normalizador.setCorreo(correo);
    return usuarios_.buscarPorCorreo(normalizador.getCorreo());
}

std::int64_t ServicioCertificados::contarCertificadosDeUsuarioVigentes() const {
    return usuarios_.contarConCertificadoVigente();
}

ResultadoGeneracion ServicioCertificados::generarAdministrador(const Titular& titular, bool confirmaRegeneracion) {
    const bool yaExiste = administradores_.obtenerActivo().has_value();
    if (yaExiste && !confirmaRegeneracion) {
        throw ErrorAplicacion(409, "REQUIERE_CONFIRMACION",
                              "Ya existe un certificado de administrador. Regenerarlo invalida la verificación "
                              "de TODOS los certificados de usuario emitidos hasta ahora. Confirma para continuar.");
    }

    FirmaElectronicaAdmin admin(titular);
    admin.generar();

    {
        Transaccion transaccion(baseDatos_);
        const std::int64_t certificadoId = certificados_.registrar(admin.getCertificado());
        administradores_.registrarNuevo(admin.getTitular(), certificadoId);
        transaccion.confirmar();
    }

    ResultadoGeneracion resultado(admin, yaExiste);
    admin.descartarLlavePrivada();  // a partir de aquí la llave solo existe en la respuesta HTTP
    return resultado;
}

ResultadoGeneracion ServicioCertificados::generarUsuario(const Titular& titular, const std::string& llaveAdminPEM,
                                                         bool confirmaRegeneracion) {
    titular.validar();

    const std::optional<Administrador> registroAdmin = administradores_.obtenerActivo();
    if (!registroAdmin) {
        throw ErrorAplicacion(409, "SIN_ADMINISTRADOR",
                              "Todavía no existe un certificado de administrador. Sin él nadie puede firmar tu "
                              "certificado. Pide al administrador que genere el suyo en el Panel de "
                              "administrador y vuelve a intentarlo.");
    }
    if (llaveAdminPEM.empty()) {
        throw ErrorAplicacion(400, "FALTA_LLAVE_ADMIN",
                              "Falta la llave privada del administrador. El administrador debe cargarla para "
                              "autorizar (firmar) tu certificado; el sistema no la guarda.");
    }

    const std::optional<Usuario> existente = usuarios_.buscarPorCorreo(titular.getCorreo());
    const bool esRegeneracion = existente.has_value() && existente->getCertificadoVigenteId() != 0;
    if (esRegeneracion && !confirmaRegeneracion) {
        throw ErrorAplicacion(409, "REQUIERE_CONFIRMACION",
                              "Ya existe un certificado para " + titular.getCorreo() +
                                  ". Si lo regeneras, las firmas que hayas hecho con tu llave anterior ya no se "
                                  "podrán verificar con la nueva. Confirma para continuar.");
    }

    // El emisor se arma con el certificado guardado + la llave cargada; si no son pareja, falla aquí.
    FirmaElectronicaAdmin emisor{Certificado(registroAdmin->getCertificadoPEM()), LlavePrivada(llaveAdminPEM)};

    FirmaElectronicaUsuario usuario(titular, emisor);
    usuario.generar();

    {
        Transaccion transaccion(baseDatos_);
        const std::int64_t certificadoId = certificados_.registrar(usuario.getCertificado());
        usuarios_.registrarEmision(usuario.getTitular(), certificadoId, registroAdmin->getId());
        transaccion.confirmar();
    }

    ResultadoGeneracion resultado(usuario, esRegeneracion);
    usuario.descartarLlavePrivada();
    emisor.descartarLlavePrivada();
    return resultado;
}

// --------------------------------------------------------------------------- SolicitudVerificada

SolicitudVerificada::SolicitudVerificada(SolicitudEmpleo solicitud,
                                         const std::optional<Certificado>& certificadoAdmin,
                                         bool esCertificadoVigenteDelUsuario)
    : solicitud_(std::move(solicitud)),
      certificado_(solicitud_.getCertificadoPEM()),
      resultadoFirma_(solicitud_, certificado_),
      resultadoCadena_(certificado_, certificadoAdmin),
      esCertificadoVigenteDelUsuario_(esCertificadoVigenteDelUsuario) {}

// --------------------------------------------------------------------------- ServicioSolicitudes

ServicioSolicitudes::ServicioSolicitudes(BaseDatos& baseDatos, RepositorioSolicitudes& solicitudes,
                                         RepositorioCertificados& certificados,
                                         RepositorioAdministradores& administradores, RepositorioUsuarios& usuarios)
    : baseDatos_(baseDatos),
      solicitudes_(solicitudes),
      certificados_(certificados),
      administradores_(administradores),
      usuarios_(usuarios) {}

std::optional<Certificado> ServicioSolicitudes::certificadoAdminActual() const {
    const std::optional<Administrador> admin = administradores_.obtenerActivo();
    if (!admin) {
        return std::nullopt;
    }
    return Certificado(admin->getCertificadoPEM());
}

SolicitudVerificada ServicioSolicitudes::verificar(SolicitudEmpleo solicitud,
                                                   const std::optional<Certificado>& admin) const {
    const bool vigente = usuarios_.esEmisionVigente(solicitud.getCertificadoId());
    return SolicitudVerificada(std::move(solicitud), admin, vigente);
}

SolicitudVerificada ServicioSolicitudes::recibir(SolicitudEmpleo solicitud, const std::string& llavePrivadaPEM,
                                                 const std::string& certificadoPEM) {
    solicitud.validar();
    if (llavePrivadaPEM.empty()) {
        throw ErrorAplicacion(400, "FALTA_LLAVE",
                              "Carga tu llave privada («..._llave_privada.pem»): se necesita para firmar la "
                              "solicitud y no se guarda en el sistema.");
    }
    if (certificadoPEM.empty()) {
        throw ErrorAplicacion(400, "FALTA_CERTIFICADO",
                              "Carga tu certificado («..._certificado.crt»): se guarda junto con la solicitud "
                              "para poder verificar la firma.");
    }

    // Si la llave no es pareja del certificado, el constructor lanza un error claro.
    FirmaElectronicaUsuario firmante{Certificado(certificadoPEM), LlavePrivada(llavePrivadaPEM)};

    solicitud.setFechaEnvio(fechaHoraLocal());
    solicitud.setFirmaHex(firmante.firmar(solicitud.construirCadenaOriginal()));
    firmante.descartarLlavePrivada();

    std::int64_t id = 0;
    {
        Transaccion transaccion(baseDatos_);
        const std::int64_t certificadoId = certificados_.registrar(firmante.getCertificado());
        solicitud.setCertificadoId(certificadoId);
        solicitud.setUsuarioId(usuarios_.buscarIdPorCertificado(certificadoId));
        id = solicitudes_.guardar(solicitud);
        transaccion.confirmar();
    }
    return obtenerVerificada(id);
}

std::vector<SolicitudVerificada> ServicioSolicitudes::listarVerificadas() const {
    const std::optional<Certificado> admin = certificadoAdminActual();
    std::vector<SolicitudVerificada> resultado;
    for (SolicitudEmpleo& solicitud : solicitudes_.listar()) {
        resultado.push_back(verificar(std::move(solicitud), admin));
    }
    return resultado;
}

SolicitudVerificada ServicioSolicitudes::obtenerVerificada(std::int64_t id) const {
    std::optional<SolicitudEmpleo> solicitud = solicitudes_.buscarPorId(id);
    if (!solicitud) {
        throw ErrorAplicacion(404, "NO_ENCONTRADA", "No existe la solicitud #" + std::to_string(id) + ".");
    }
    return verificar(std::move(*solicitud), certificadoAdminActual());
}

}  // namespace firma
