#pragma once

#include <optional>
#include <string>

#include "crypto/Certificado.hpp"
#include "crypto/LlavePrivada.hpp"
#include "modelo/Titular.hpp"

namespace firma {

/**
 * Clase abstracta con todo lo que comparten el administrador y el usuario:
 *   1. generar la llave privada RSA (2048 bits),
 *   2. derivar la llave pública,
 *   3. crear el CSR con los datos del titular,
 *   4. firmar el CSR  <- este paso es el ÚNICO que cambia entre clases hijas,
 *      por eso es un método virtual puro (firmarCSR).
 * También sabe firmar una cadena original con SHA-512.
 */
class FirmaElectronica {
public:
    static constexpr int BITS_LLAVE = 2048;
    static constexpr long DIAS_VIGENCIA = 1825;  // 5 años

    explicit FirmaElectronica(const Titular& titular);

    /** Se usa cuando la llave y el certificado ya existen (fueron cargados como archivos). */
    FirmaElectronica(Certificado certificado, LlavePrivada llavePrivada);

    virtual ~FirmaElectronica() = default;

    FirmaElectronica(const FirmaElectronica&) = delete;
    FirmaElectronica& operator=(const FirmaElectronica&) = delete;

    /** Ejecuta los cuatro pasos de creación (método plantilla). */
    void generar();

    const Titular& getTitular() const { return titular_; }
    void setTitular(const Titular& titular);

    bool tieneLlavePrivada() const { return llavePrivada_.has_value(); }
    bool tieneCertificado() const { return certificado_.has_value(); }

    std::string getLlavePrivadaPEM() const;
    std::string getLlavePublicaPEM() const;
    std::string getCertificadoPEM() const;
    const Certificado& getCertificado() const;

    /** Olvida la llave privada (después de entregarla para su descarga). */
    void descartarLlavePrivada() { llavePrivada_.reset(); }

    /** Firma la cadena original con la llave privada del titular (SHA-512, hexadecimal). */
    std::string firmar(const std::string& cadenaOriginal) const;

    /** Verifica una firma usando la llave pública del propio certificado. */
    bool verificar(const std::string& cadenaOriginal, const std::string& firmaHex) const;

    /** "administrador" o "usuario": se usa en mensajes y nombres de archivo. */
    virtual std::string getTipo() const = 0;

    /** Prefijo para los nombres de los tres archivos que se descargan. */
    virtual std::string getPrefijoArchivos() const = 0;

protected:
    /** Paso 4: cada clase hija decide quién firma el CSR. */
    virtual PtrX509 firmarCSR(X509_REQ* csr) const = 0;

    /**
     * Crea un certificado sin firmar a partir del CSR: versión, número de serie aleatorio,
     * vigencia de 1825 días, sujeto y llave pública del CSR, y el emisor indicado.
     */
    PtrX509 crearCertificadoSinFirmar(X509_REQ* csr, const X509_NAME* nombreEmisor) const;

    /** Agrega una extensión X.509 v3 (basicConstraints, keyUsage, ...). */
    void agregarExtension(X509* certificado, X509* emisor, int nid, const char* valor) const;

    /** Firma un certificado con SHA-512 usando la llave del emisor. */
    void firmarCertificado(X509* certificado, EVP_PKEY* llaveEmisor) const;

    const LlavePrivada& getLlavePrivada() const;

private:
    PtrCSR crearCSR() const;

    Titular titular_;
    std::optional<LlavePrivada> llavePrivada_;
    std::optional<Certificado> certificado_;
};

}  // namespace firma
