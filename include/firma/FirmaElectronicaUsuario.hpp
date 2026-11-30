#pragma once

#include "firma/FirmaElectronica.hpp"
#include "firma/FirmaElectronicaAdmin.hpp"

namespace firma {

/**
 * Usuario de la organización. Su CSR lo firma el administrador (no es autofirmado)
 * y con su propia llave privada firma documentos, como la solicitud de empleo.
 */
class FirmaElectronicaUsuario : public FirmaElectronica {
public:
    /** Para generar un usuario nuevo: necesita al administrador que firmará su certificado. */
    FirmaElectronicaUsuario(const Titular& titular, const FirmaElectronicaAdmin& emisor);

    /** Para firmar documentos con un par llave/certificado que el usuario vuelve a cargar. */
    FirmaElectronicaUsuario(Certificado certificado, LlavePrivada llavePrivada);

    std::string getTipo() const override { return "usuario"; }
    std::string getPrefijoArchivos() const override;

protected:
    /** El CSR del usuario lo firma el administrador. */
    PtrX509 firmarCSR(X509_REQ* csr) const override;

private:
    const FirmaElectronicaAdmin* emisor_ = nullptr;
};

}  // namespace firma
