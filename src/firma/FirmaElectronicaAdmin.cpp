#include "firma/FirmaElectronicaAdmin.hpp"

#include <openssl/x509v3.h>

#include "ErrorAplicacion.hpp"

namespace firma {

FirmaElectronicaAdmin::FirmaElectronicaAdmin(const Titular& titular) : FirmaElectronica(titular) {}

FirmaElectronicaAdmin::FirmaElectronicaAdmin(Certificado certificado, LlavePrivada llavePrivada)
    : FirmaElectronica(std::move(certificado), std::move(llavePrivada)) {
    if (!getCertificado().esAutofirmado()) {
        throw ErrorAplicacion(400, "NO_ES_RAIZ",
                              "El certificado del administrador no es autofirmado, así que no puede actuar "
                              "como raíz de la cadena de confianza.");
    }
}

PtrX509 FirmaElectronicaAdmin::firmarCSR(X509_REQ* csr) const {
    PtrX509 certificado = crearCertificadoSinFirmar(csr, X509_REQ_get_subject_name(csr));
    X509* propio = certificado.get();
    agregarExtension(propio, propio, NID_basic_constraints, "critical,CA:TRUE,pathlen:0");
    agregarExtension(propio, propio, NID_key_usage, "critical,keyCertSign,cRLSign,digitalSignature");
    agregarExtension(propio, propio, NID_subject_key_identifier, "hash");
    agregarExtension(propio, propio, NID_authority_key_identifier, "keyid:always");
    firmarCertificado(propio, getLlavePrivada().get());
    return certificado;
}

PtrX509 FirmaElectronicaAdmin::emitirCertificadoPara(X509_REQ* csrUsuario) const {
    X509* raiz = getCertificado().get();
    PtrX509 certificado = crearCertificadoSinFirmar(csrUsuario, X509_get_subject_name(raiz));
    X509* nuevo = certificado.get();
    agregarExtension(nuevo, raiz, NID_basic_constraints, "critical,CA:FALSE");
    agregarExtension(nuevo, raiz, NID_key_usage, "critical,digitalSignature,nonRepudiation");
    agregarExtension(nuevo, raiz, NID_subject_key_identifier, "hash");
    agregarExtension(nuevo, raiz, NID_authority_key_identifier, "keyid:always");
    firmarCertificado(nuevo, getLlavePrivada().get());
    return certificado;
}

}  // namespace firma
