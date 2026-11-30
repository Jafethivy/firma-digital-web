#pragma once

#include "firma/FirmaElectronica.hpp"

namespace firma {

/**
 * Autoridad certificadora interna (raíz de la cadena de confianza).
 * Firma su propio CSR (certificado autofirmado) y además emite los
 * certificados de los usuarios.
 */
class FirmaElectronicaAdmin : public FirmaElectronica {
public:
    /** Para generar un administrador nuevo a partir de sus datos. */
    explicit FirmaElectronicaAdmin(const Titular& titular);

    /**
     * Para usar a un administrador existente como emisor: su certificado (guardado
     * en la BD) y su llave privada (que el administrador vuelve a cargar).
     */
    FirmaElectronicaAdmin(Certificado certificado, LlavePrivada llavePrivada);

    /** Firma el CSR de un usuario: el resultado muestra al administrador como emisor. */
    PtrX509 emitirCertificadoPara(X509_REQ* csrUsuario) const;

    std::string getTipo() const override { return "administrador"; }
    std::string getPrefijoArchivos() const override { return "admin"; }

protected:
    /** Raíz: el administrador firma su propio CSR con su propia llave. */
    PtrX509 firmarCSR(X509_REQ* csr) const override;
};

}  // namespace firma
