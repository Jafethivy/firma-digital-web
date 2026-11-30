#pragma once

#include <string>

#include "crypto/RecursosOpenSSL.hpp"
#include "modelo/Titular.hpp"

namespace firma {

/**
 * Envoltura de un certificado X.509. Un certificado es información pública:
 * ata una llave pública con una identidad, por eso sí puede guardarse en la
 * base de datos.
 */
class Certificado {
public:
    /** Lee un certificado en formato PEM. Lanza ErrorAplicacion si no es válido. */
    explicit Certificado(const std::string& pem);

    /** Toma posesión de un X509 ya construido (por ejemplo, recién emitido). */
    explicit Certificado(PtrX509 x509);

    Certificado(const Certificado& otro);
    Certificado& operator=(const Certificado& otro);
    Certificado(Certificado&&) noexcept = default;
    Certificado& operator=(Certificado&&) noexcept = default;

    X509* get() const { return x509_.get(); }

    std::string getPEM() const;
    std::string getLlavePublicaPEM() const;
    std::string getSujeto() const;
    std::string getEmisor() const;
    Titular getTitular() const;
    std::string getNumeroSerie() const;
    std::string getValidoDesde() const;
    std::string getValidoHasta() const;
    std::string getHuellaSHA256() const;

    /** El emisor es el mismo sujeto y la firma del certificado verifica con su propia llave. */
    bool esAutofirmado() const;

    /**
     * ¿Este certificado fue firmado por el titular de "emisor"?
     * Revisa que el nombre del emisor coincida y que la firma del certificado
     * verifique con la llave pública del emisor (no con la propia).
     */
    bool fueEmitidoPor(const Certificado& emisor) const;

    /** La fecha actual cae dentro del periodo de vigencia. */
    bool estaVigente() const;

    /**
     * Verifica una firma SHA-512 (en hexadecimal) sobre la cadena original,
     * usando la llave pública que trae este certificado.
     */
    bool verificarFirma(const std::string& cadenaOriginal, const std::string& firmaHex) const;

private:
    PtrX509 x509_;
};

}  // namespace firma
