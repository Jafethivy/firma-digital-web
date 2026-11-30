#include "datos/Repositorios.hpp"

namespace firma {

namespace {

/** Llena los 7 campos del DN de un titular a partir de columnas consecutivas. */
void leerTitular(const Sentencia& fila, int primeraColumna, Titular& titular) {
    titular.setNombreComun(fila.texto(primeraColumna));
    titular.setCorreo(fila.texto(primeraColumna + 1));
    titular.setOrganizacion(fila.texto(primeraColumna + 2));
    titular.setUnidadOrganizacional(fila.texto(primeraColumna + 3));
    titular.setLocalidad(fila.texto(primeraColumna + 4));
    titular.setEstado(fila.texto(primeraColumna + 5));
    titular.setPais(fila.texto(primeraColumna + 6));
}

/** Enlaza los 7 campos del DN a partir del parámetro indicado. */
void enlazarTitular(Sentencia& sentencia, int primerParametro, const Titular& titular) {
    sentencia.enlazar(primerParametro, titular.getNombreComun())
        .enlazar(primerParametro + 1, titular.getCorreo())
        .enlazar(primerParametro + 2, titular.getOrganizacion())
        .enlazar(primerParametro + 3, titular.getUnidadOrganizacional())
        .enlazar(primerParametro + 4, titular.getLocalidad())
        .enlazar(primerParametro + 5, titular.getEstado())
        .enlazar(primerParametro + 6, titular.getPais());
}

}  // namespace

std::int64_t Repositorio::contar() const {
    auto bloqueo = bloquear();
    Sentencia consulta = baseDatos_.preparar("SELECT COUNT(*) FROM " + getNombreTabla());
    return consulta.siguiente() ? consulta.entero(0) : 0;
}

// --------------------------------------------------------------------------- certificados

std::int64_t RepositorioCertificados::registrar(const Certificado& certificado) {
    auto bloqueo = bloquear();
    const std::string huella = certificado.getHuellaSHA256();
    Sentencia buscar = getBaseDatos().preparar("SELECT id FROM certificado WHERE huella_sha256 = ?");
    buscar.enlazar(1, huella);
    if (buscar.siguiente()) {
        return buscar.entero(0);
    }

    Sentencia insertar = getBaseDatos().preparar(
        "INSERT INTO certificado (numero_serie, huella_sha256, sujeto, emisor, valido_desde, valido_hasta, "
        "es_autofirmado, contenido_pem) VALUES (?, ?, ?, ?, ?, ?, ?, ?)");
    insertar.enlazar(1, certificado.getNumeroSerie())
        .enlazar(2, huella)
        .enlazar(3, certificado.getSujeto())
        .enlazar(4, certificado.getEmisor())
        .enlazar(5, certificado.getValidoDesde())
        .enlazar(6, certificado.getValidoHasta())
        .enlazar(7, static_cast<std::int64_t>(certificado.esAutofirmado() ? 1 : 0))
        .enlazar(8, certificado.getPEM());
    insertar.ejecutar();
    return getBaseDatos().ultimoIdInsertado();
}

// --------------------------------------------------------------------------- administradores

std::optional<Administrador> RepositorioAdministradores::obtenerActivo() const {
    auto bloqueo = bloquear();
    Sentencia consulta = getBaseDatos().preparar(
        "SELECT a.id, a.nombre_comun, a.correo, a.organizacion, a.unidad_organizacional, a.localidad, "
        "a.estado, a.pais, a.certificado_id, c.contenido_pem, a.creado_en "
        "FROM administrador a JOIN certificado c ON c.id = a.certificado_id WHERE a.activo = 1");
    if (!consulta.siguiente()) {
        return std::nullopt;
    }
    Administrador admin;
    admin.setId(consulta.entero(0));
    leerTitular(consulta, 1, admin);
    admin.setCertificadoId(consulta.entero(8));
    admin.setCertificadoPEM(consulta.texto(9));
    admin.setCreadoEn(consulta.texto(10));
    admin.setActivo(true);
    return admin;
}

Administrador RepositorioAdministradores::registrarNuevo(const Titular& titular, std::int64_t certificadoId) {
    auto bloqueo = bloquear();
    getBaseDatos()
        .preparar("UPDATE administrador SET activo = 0, reemplazado_en = datetime('now','localtime') "
                  "WHERE activo = 1")
        .ejecutar();

    Sentencia insertar = getBaseDatos().preparar(
        "INSERT INTO administrador (nombre_comun, correo, organizacion, unidad_organizacional, localidad, "
        "estado, pais, certificado_id) VALUES (?, ?, ?, ?, ?, ?, ?, ?)");
    enlazarTitular(insertar, 1, titular);
    insertar.enlazar(8, certificadoId);
    insertar.ejecutar();

    return *obtenerActivo();
}

// --------------------------------------------------------------------------- usuarios

std::optional<Usuario> RepositorioUsuarios::buscarPorCorreo(const std::string& correo) const {
    auto bloqueo = bloquear();
    Sentencia consulta = getBaseDatos().preparar(
        "SELECT u.id, u.nombre_comun, u.correo, u.organizacion, u.unidad_organizacional, u.localidad, "
        "u.estado, u.pais, u.creado_en, IFNULL(e.certificado_id, 0) "
        "FROM usuario u LEFT JOIN emision_certificado e ON e.usuario_id = u.id AND e.vigente = 1 "
        "WHERE u.correo = ?");
    consulta.enlazar(1, correo);
    if (!consulta.siguiente()) {
        return std::nullopt;
    }
    Usuario usuario;
    usuario.setId(consulta.entero(0));
    leerTitular(consulta, 1, usuario);
    usuario.setCreadoEn(consulta.texto(8));
    usuario.setCertificadoVigenteId(consulta.entero(9));
    return usuario;
}

Usuario RepositorioUsuarios::registrarEmision(const Titular& titular, std::int64_t certificadoId,
                                              std::int64_t administradorId) {
    auto bloqueo = bloquear();
    Sentencia guardar = getBaseDatos().preparar(
        "INSERT INTO usuario (nombre_comun, correo, organizacion, unidad_organizacional, localidad, estado, pais) "
        "VALUES (?, ?, ?, ?, ?, ?, ?) "
        "ON CONFLICT(correo) DO UPDATE SET nombre_comun = excluded.nombre_comun, "
        "organizacion = excluded.organizacion, unidad_organizacional = excluded.unidad_organizacional, "
        "localidad = excluded.localidad, estado = excluded.estado, pais = excluded.pais, "
        "actualizado_en = datetime('now','localtime')");
    enlazarTitular(guardar, 1, titular);
    guardar.ejecutar();

    const std::int64_t usuarioId = buscarPorCorreo(titular.getCorreo())->getId();

    Sentencia reemplazar = getBaseDatos().preparar(
        "UPDATE emision_certificado SET vigente = 0, reemplazado_en = datetime('now','localtime') "
        "WHERE usuario_id = ? AND vigente = 1");
    reemplazar.enlazar(1, usuarioId);
    reemplazar.ejecutar();

    Sentencia emitir = getBaseDatos().preparar(
        "INSERT INTO emision_certificado (usuario_id, certificado_id, administrador_id) VALUES (?, ?, ?)");
    emitir.enlazar(1, usuarioId).enlazar(2, certificadoId).enlazar(3, administradorId);
    emitir.ejecutar();

    return *buscarPorCorreo(titular.getCorreo());
}

std::int64_t RepositorioUsuarios::buscarIdPorCertificado(std::int64_t certificadoId) const {
    auto bloqueo = bloquear();
    Sentencia consulta =
        getBaseDatos().preparar("SELECT usuario_id FROM emision_certificado WHERE certificado_id = ?");
    consulta.enlazar(1, certificadoId);
    return consulta.siguiente() ? consulta.entero(0) : 0;
}

bool RepositorioUsuarios::esEmisionVigente(std::int64_t certificadoId) const {
    auto bloqueo = bloquear();
    Sentencia consulta =
        getBaseDatos().preparar("SELECT vigente FROM emision_certificado WHERE certificado_id = ?");
    consulta.enlazar(1, certificadoId);
    return consulta.siguiente() && consulta.entero(0) == 1;
}

std::int64_t RepositorioUsuarios::contarConCertificadoVigente() const {
    auto bloqueo = bloquear();
    Sentencia consulta = getBaseDatos().preparar("SELECT COUNT(*) FROM emision_certificado WHERE vigente = 1");
    return consulta.siguiente() ? consulta.entero(0) : 0;
}

// --------------------------------------------------------------------------- solicitudes

std::int64_t RepositorioSolicitudes::guardar(const SolicitudEmpleo& solicitud) {
    auto bloqueo = bloquear();
    Sentencia insertar = getBaseDatos().preparar(
        "INSERT INTO solicitud_empleo (certificado_id, usuario_id, nombre_completo, correo, telefono, puesto, "
        "escolaridad, anios_experiencia, motivacion, fecha_envio, cadena_original, firma_hex) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");
    insertar.enlazar(1, solicitud.getCertificadoId())
        .enlazarNuloSiCero(2, solicitud.getUsuarioId())
        .enlazar(3, solicitud.getNombreCompleto())
        .enlazar(4, solicitud.getCorreo())
        .enlazar(5, solicitud.getTelefono())
        .enlazar(6, solicitud.getPuesto())
        .enlazar(7, solicitud.getEscolaridad())
        .enlazar(8, static_cast<std::int64_t>(solicitud.getAniosExperiencia()))
        .enlazar(9, solicitud.getMotivacion())
        .enlazar(10, solicitud.getFechaEnvio())
        .enlazar(11, solicitud.construirCadenaOriginal())
        .enlazar(12, solicitud.getFirmaHex());
    insertar.ejecutar();
    return getBaseDatos().ultimoIdInsertado();
}

SolicitudEmpleo RepositorioSolicitudes::leerFila(const Sentencia& fila) const {
    SolicitudEmpleo solicitud;
    solicitud.setId(fila.entero(0));
    solicitud.setNombreCompleto(fila.texto(1));
    solicitud.setCorreo(fila.texto(2));
    solicitud.setTelefono(fila.texto(3));
    solicitud.setPuesto(fila.texto(4));
    solicitud.setEscolaridad(fila.texto(5));
    solicitud.setAniosExperiencia(static_cast<int>(fila.entero(6)));
    solicitud.setMotivacion(fila.texto(7));
    solicitud.setFechaEnvio(fila.texto(8));
    solicitud.setFirmaHex(fila.texto(9));
    solicitud.setCertificadoId(fila.entero(10));
    solicitud.setUsuarioId(fila.entero(11));
    solicitud.setCertificadoPEM(fila.texto(12));
    solicitud.setCadenaOriginalGuardada(fila.texto(13));
    return solicitud;
}

std::vector<SolicitudEmpleo> RepositorioSolicitudes::listar() const {
    auto bloqueo = bloquear();
    Sentencia consulta = getBaseDatos().preparar(std::string(CONSULTA_BASE) + "ORDER BY s.id DESC");
    std::vector<SolicitudEmpleo> solicitudes;
    while (consulta.siguiente()) {
        solicitudes.push_back(leerFila(consulta));
    }
    return solicitudes;
}

std::optional<SolicitudEmpleo> RepositorioSolicitudes::buscarPorId(std::int64_t id) const {
    auto bloqueo = bloquear();
    Sentencia consulta = getBaseDatos().preparar(std::string(CONSULTA_BASE) + "WHERE s.id = ?");
    consulta.enlazar(1, id);
    if (!consulta.siguiente()) {
        return std::nullopt;
    }
    return leerFila(consulta);
}

}  // namespace firma
