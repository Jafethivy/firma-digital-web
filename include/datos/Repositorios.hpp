#pragma once

#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "crypto/Certificado.hpp"
#include "datos/BaseDatos.hpp"
#include "modelo/Entidades.hpp"
#include "modelo/SolicitudEmpleo.hpp"

namespace firma {

/**
 * Base de todos los repositorios: guarda la conexión, el candado y la lógica
 * que comparten (contar registros). Cada hijo solo indica su tabla y sus consultas.
 */
class Repositorio {
public:
    explicit Repositorio(BaseDatos& baseDatos) : baseDatos_(baseDatos) {}
    virtual ~Repositorio() = default;

    std::int64_t contar() const;

protected:
    virtual std::string getNombreTabla() const = 0;

    BaseDatos& getBaseDatos() const { return baseDatos_; }
    std::unique_lock<std::recursive_mutex> bloquear() const {
        return std::unique_lock<std::recursive_mutex>(baseDatos_.getCandado());
    }

private:
    BaseDatos& baseDatos_;
};

class RepositorioCertificados : public Repositorio {
public:
    using Repositorio::Repositorio;

    /** Guarda el certificado si es nuevo (por huella SHA-256) y devuelve su id. */
    std::int64_t registrar(const Certificado& certificado);

protected:
    std::string getNombreTabla() const override { return "certificado"; }
};

class RepositorioAdministradores : public Repositorio {
public:
    using Repositorio::Repositorio;

    std::optional<Administrador> obtenerActivo() const;

    /** Desactiva al administrador anterior (si lo hay) y registra al nuevo como activo. */
    Administrador registrarNuevo(const Titular& titular, std::int64_t certificadoId);

protected:
    std::string getNombreTabla() const override { return "administrador"; }
};

class RepositorioUsuarios : public Repositorio {
public:
    using Repositorio::Repositorio;

    std::optional<Usuario> buscarPorCorreo(const std::string& correo) const;

    /**
     * Crea o actualiza al usuario, marca su emisión anterior como reemplazada
     * y registra la nueva emisión como vigente.
     */
    Usuario registrarEmision(const Titular& titular, std::int64_t certificadoId, std::int64_t administradorId);

    /** Id del usuario al que se emitió ese certificado (0 si no es de ningún usuario). */
    std::int64_t buscarIdPorCertificado(std::int64_t certificadoId) const;

    /** ¿Ese certificado es la emisión vigente de su usuario? */
    bool esEmisionVigente(std::int64_t certificadoId) const;

    /** Cuántos usuarios tienen un certificado vigente (se ven afectados si el admin regenera). */
    std::int64_t contarConCertificadoVigente() const;

protected:
    std::string getNombreTabla() const override { return "usuario"; }
};

class RepositorioSolicitudes : public Repositorio {
public:
    using Repositorio::Repositorio;

    std::int64_t guardar(const SolicitudEmpleo& solicitud);
    std::vector<SolicitudEmpleo> listar() const;
    std::optional<SolicitudEmpleo> buscarPorId(std::int64_t id) const;

protected:
    std::string getNombreTabla() const override { return "solicitud_empleo"; }

private:
    static constexpr const char* CONSULTA_BASE =
        "SELECT s.id, s.nombre_completo, s.correo, s.telefono, s.puesto, s.escolaridad, "
        "s.anios_experiencia, s.motivacion, s.fecha_envio, s.firma_hex, s.certificado_id, "
        "IFNULL(s.usuario_id, 0), c.contenido_pem, s.cadena_original "
        "FROM solicitud_empleo s JOIN certificado c ON c.id = s.certificado_id ";

    SolicitudEmpleo leerFila(const Sentencia& fila) const;
};

}  // namespace firma
