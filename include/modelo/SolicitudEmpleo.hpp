#pragma once

#include <cstdint>
#include <string>

namespace firma {

/**
 * Solicitud de empleo firmada por un usuario.
 * La "cadena original" se construye siempre a partir de los campos, en un orden
 * fijo, para que al revisar se firme/verifique exactamente el mismo texto.
 */
class SolicitudEmpleo {
public:
    static constexpr const char* VERSION_FORMATO = "SOLICITUD_EMPLEO|1.0";

    std::int64_t getId() const { return id_; }
    const std::string& getNombreCompleto() const { return nombreCompleto_; }
    const std::string& getCorreo() const { return correo_; }
    const std::string& getTelefono() const { return telefono_; }
    const std::string& getPuesto() const { return puesto_; }
    const std::string& getEscolaridad() const { return escolaridad_; }
    int getAniosExperiencia() const { return aniosExperiencia_; }
    const std::string& getMotivacion() const { return motivacion_; }
    const std::string& getFechaEnvio() const { return fechaEnvio_; }
    const std::string& getFirmaHex() const { return firmaHex_; }
    std::int64_t getCertificadoId() const { return certificadoId_; }
    std::int64_t getUsuarioId() const { return usuarioId_; }
    const std::string& getCertificadoPEM() const { return certificadoPEM_; }
    const std::string& getCadenaOriginalGuardada() const { return cadenaOriginalGuardada_; }

    void setId(std::int64_t valor) { id_ = valor; }
    void setNombreCompleto(const std::string& valor);
    void setCorreo(const std::string& valor);
    void setTelefono(const std::string& valor);
    void setPuesto(const std::string& valor);
    void setEscolaridad(const std::string& valor);
    void setAniosExperiencia(int valor);
    void setMotivacion(const std::string& valor);
    void setFechaEnvio(const std::string& valor) { fechaEnvio_ = valor; }
    void setFirmaHex(const std::string& valor) { firmaHex_ = valor; }
    void setCertificadoId(std::int64_t valor) { certificadoId_ = valor; }
    void setUsuarioId(std::int64_t valor) { usuarioId_ = valor; }
    void setCertificadoPEM(const std::string& valor) { certificadoPEM_ = valor; }
    void setCadenaOriginalGuardada(const std::string& valor) { cadenaOriginalGuardada_ = valor; }

    /** Revisa los campos y lanza ErrorAplicacion con un mensaje claro si algo falta. */
    void validar() const;

    /** ||SOLICITUD_EMPLEO|1.0|fecha|nombre|correo|teléfono|puesto|escolaridad|años|motivación|| */
    std::string construirCadenaOriginal() const;

private:
    std::int64_t id_ = 0;
    std::string nombreCompleto_;
    std::string correo_;
    std::string telefono_;
    std::string puesto_;
    std::string escolaridad_;
    int aniosExperiencia_ = 0;
    std::string motivacion_;
    std::string fechaEnvio_;
    std::string firmaHex_;
    std::int64_t certificadoId_ = 0;
    std::int64_t usuarioId_ = 0;  // 0 = el certificado no pertenece a un usuario registrado
    std::string certificadoPEM_;
    std::string cadenaOriginalGuardada_;
};

}  // namespace firma
