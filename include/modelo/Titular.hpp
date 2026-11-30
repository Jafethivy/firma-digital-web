#pragma once

#include <openssl/x509.h>

#include <string>

namespace firma {

/**
 * Datos de identidad (Distinguished Name) de quien posee un certificado.
 * Es la clase base de Administrador y Usuario: ambos son "titulares" de
 * un certificado y comparten exactamente los mismos campos del DN.
 */
class Titular {
public:
    Titular();
    virtual ~Titular() = default;

    const std::string& getNombreComun() const { return nombreComun_; }
    const std::string& getCorreo() const { return correo_; }
    const std::string& getOrganizacion() const { return organizacion_; }
    const std::string& getUnidadOrganizacional() const { return unidadOrganizacional_; }
    const std::string& getLocalidad() const { return localidad_; }
    const std::string& getEstado() const { return estado_; }
    const std::string& getPais() const { return pais_; }

    void setNombreComun(const std::string& valor);
    void setCorreo(const std::string& valor);
    void setOrganizacion(const std::string& valor);
    void setUnidadOrganizacional(const std::string& valor);
    void setLocalidad(const std::string& valor);
    void setEstado(const std::string& valor);
    void setPais(const std::string& valor);

    /** Copia solo los datos de identidad desde otro titular. */
    void copiarIdentidadDe(const Titular& otro);

    /**
     * Revisa que todos los campos obligatorios estén completos y bien formados.
     * Lanza ErrorAplicacion con un mensaje que indica exactamente qué falta.
     */
    void validar() const;

    /** Escribe los campos en un X509_NAME (sujeto de un CSR o certificado). */
    void escribirEn(X509_NAME* nombre) const;

    /** Llena los campos a partir de un X509_NAME (por ejemplo, el sujeto de un certificado). */
    void leerDe(const X509_NAME* nombre);

private:
    std::string nombreComun_;
    std::string correo_;
    std::string organizacion_;
    std::string unidadOrganizacional_;
    std::string localidad_;
    std::string estado_;
    std::string pais_;
};

}  // namespace firma
