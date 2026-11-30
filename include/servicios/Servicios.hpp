#pragma once

#include <optional>
#include <string>
#include <vector>

#include "datos/Repositorios.hpp"
#include "firma/FirmaElectronica.hpp"
#include "firma/Verificacion.hpp"

namespace firma {

/**
 * Un archivo que se entrega al navegador para su descarga. Si el contenido es
 * secreto (una llave privada), se borra de la memoria al destruir el objeto.
 */
class ArchivoDescarga {
public:
    ArchivoDescarga(std::string nombre, std::string descripcion, std::string contenido, bool esSecreto);
    ~ArchivoDescarga();
    ArchivoDescarga(ArchivoDescarga&&) noexcept = default;
    ArchivoDescarga& operator=(ArchivoDescarga&&) noexcept = default;

    const std::string& getNombre() const { return nombre_; }
    const std::string& getDescripcion() const { return descripcion_; }
    const std::string& getContenido() const { return contenido_; }
    bool esSecreto() const { return esSecreto_; }

private:
    std::string nombre_;
    std::string descripcion_;
    std::string contenido_;
    bool esSecreto_;
};

/** Resultado de generar llaves + certificado: los 3 archivos y los datos del certificado. */
class ResultadoGeneracion {
public:
    ResultadoGeneracion(const FirmaElectronica& firma, bool fueRegeneracion);

    const std::vector<ArchivoDescarga>& getArchivos() const { return archivos_; }
    const Certificado& getCertificado() const { return certificado_; }
    bool fueRegeneracion() const { return fueRegeneracion_; }

private:
    std::vector<ArchivoDescarga> archivos_;
    Certificado certificado_;
    bool fueRegeneracion_;
};

/** Generación de llaves y certificados del administrador y de los usuarios. */
class ServicioCertificados {
public:
    ServicioCertificados(BaseDatos& baseDatos, RepositorioCertificados& certificados,
                         RepositorioAdministradores& administradores, RepositorioUsuarios& usuarios);

    std::optional<Administrador> getAdministradorActivo() const;
    std::optional<Usuario> buscarUsuario(const std::string& correo) const;
    std::int64_t contarCertificadosDeUsuarioVigentes() const;

    /** Si ya existe un administrador, exige confirmación explícita para regenerar. */
    ResultadoGeneracion generarAdministrador(const Titular& titular, bool confirmaRegeneracion);

    /**
     * Requiere que exista un administrador y que se cargue SU llave privada, que solo
     * se usa en memoria para firmar el certificado del usuario y luego se descarta.
     */
    ResultadoGeneracion generarUsuario(const Titular& titular, const std::string& llaveAdminPEM,
                                       bool confirmaRegeneracion);

private:
    BaseDatos& baseDatos_;
    RepositorioCertificados& certificados_;
    RepositorioAdministradores& administradores_;
    RepositorioUsuarios& usuarios_;
};

/** Una solicitud con sus dos verificaciones independientes ya calculadas. */
class SolicitudVerificada {
public:
    SolicitudVerificada(SolicitudEmpleo solicitud, const std::optional<Certificado>& certificadoAdmin,
                        bool esCertificadoVigenteDelUsuario);

    const SolicitudEmpleo& getSolicitud() const { return solicitud_; }
    const Certificado& getCertificado() const { return certificado_; }
    const ResultadoFirma& getResultadoFirma() const { return resultadoFirma_; }
    const ResultadoCadenaConfianza& getResultadoCadena() const { return resultadoCadena_; }
    bool esCertificadoVigenteDelUsuario() const { return esCertificadoVigenteDelUsuario_; }

private:
    SolicitudEmpleo solicitud_;
    Certificado certificado_;
    ResultadoFirma resultadoFirma_;
    ResultadoCadenaConfianza resultadoCadena_;
    bool esCertificadoVigenteDelUsuario_;
};

/** Recepción, firma y revisión de solicitudes de empleo. */
class ServicioSolicitudes {
public:
    ServicioSolicitudes(BaseDatos& baseDatos, RepositorioSolicitudes& solicitudes,
                        RepositorioCertificados& certificados, RepositorioAdministradores& administradores,
                        RepositorioUsuarios& usuarios);

    /**
     * Firma la solicitud con la llave privada cargada (que se descarta al terminar)
     * y la guarda junto con la firma y el certificado del usuario.
     */
    SolicitudVerificada recibir(SolicitudEmpleo solicitud, const std::string& llavePrivadaPEM,
                                const std::string& certificadoPEM);

    std::vector<SolicitudVerificada> listarVerificadas() const;
    SolicitudVerificada obtenerVerificada(std::int64_t id) const;

private:
    std::optional<Certificado> certificadoAdminActual() const;
    SolicitudVerificada verificar(SolicitudEmpleo solicitud, const std::optional<Certificado>& admin) const;

    BaseDatos& baseDatos_;
    RepositorioSolicitudes& solicitudes_;
    RepositorioCertificados& certificados_;
    RepositorioAdministradores& administradores_;
    RepositorioUsuarios& usuarios_;
};

}  // namespace firma
