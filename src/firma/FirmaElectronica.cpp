#include "firma/FirmaElectronica.hpp"

#include <openssl/rand.h>
#include <openssl/x509v3.h>

#include "ErrorAplicacion.hpp"

namespace firma {

FirmaElectronica::FirmaElectronica(const Titular& titular) { setTitular(titular); }

FirmaElectronica::FirmaElectronica(Certificado certificado, LlavePrivada llavePrivada)
    : titular_(certificado.getTitular()) {
    if (!llavePrivada.correspondeA(certificado)) {
        throw ErrorAplicacion(400, "LLAVE_NO_CORRESPONDE",
                              "La llave privada no corresponde al certificado: son de pares distintos. "
                              "Revisa que ambos archivos se hayan descargado en la misma generación "
                              "(si regeneraste tus llaves, usa los archivos nuevos).");
    }
    certificado_.emplace(std::move(certificado));
    llavePrivada_.emplace(std::move(llavePrivada));
}

void FirmaElectronica::setTitular(const Titular& titular) {
    titular.validar();
    titular_.copiarIdentidadDe(titular);
}

void FirmaElectronica::generar() {
    titular_.validar();
    llavePrivada_.emplace(BITS_LLAVE);   // 1. llave privada (la pública se deriva de ella: paso 2)
    PtrCSR csr = crearCSR();             // 3. CSR con identidad + llave pública
    certificado_.emplace(firmarCSR(csr.get()));  // 4. firma: depende de la clase hija
}

std::string FirmaElectronica::getLlavePrivadaPEM() const { return getLlavePrivada().getPEM(); }

std::string FirmaElectronica::getLlavePublicaPEM() const {
    if (llavePrivada_) {
        return llavePrivada_->getLlavePublicaPEM();
    }
    return getCertificado().getLlavePublicaPEM();
}

std::string FirmaElectronica::getCertificadoPEM() const { return getCertificado().getPEM(); }

const Certificado& FirmaElectronica::getCertificado() const {
    if (!certificado_) {
        throw ErrorAplicacion(500, "SIN_CERTIFICADO", "Todavía no se ha generado el certificado.");
    }
    return *certificado_;
}

const LlavePrivada& FirmaElectronica::getLlavePrivada() const {
    if (!llavePrivada_) {
        throw ErrorAplicacion(400, "SIN_LLAVE_PRIVADA",
                              "Se necesita la llave privada del " + getTipo() + " para esta operación.");
    }
    return *llavePrivada_;
}

std::string FirmaElectronica::firmar(const std::string& cadenaOriginal) const {
    return getLlavePrivada().firmarSHA512(cadenaOriginal);
}

bool FirmaElectronica::verificar(const std::string& cadenaOriginal, const std::string& firmaHex) const {
    return getCertificado().verificarFirma(cadenaOriginal, firmaHex);
}

PtrCSR FirmaElectronica::crearCSR() const {
    PtrCSR csr(X509_REQ_new());
    if (!csr) {
        throw ErrorAplicacion(500, "ERROR_CSR", "No se pudo crear la solicitud de certificado (CSR).");
    }
    X509_REQ_set_version(csr.get(), 0);
    titular_.escribirEn(X509_REQ_get_subject_name(csr.get()));
    X509_REQ_set_pubkey(csr.get(), getLlavePrivada().get());
    if (X509_REQ_sign(csr.get(), getLlavePrivada().get(), EVP_sha512()) <= 0) {
        throw ErrorAplicacion(500, "ERROR_CSR", "No se pudo firmar el CSR.", openssl::ultimoError());
    }
    return csr;
}

PtrX509 FirmaElectronica::crearCertificadoSinFirmar(X509_REQ* csr, const X509_NAME* nombreEmisor) const {
    // El CSR debe venir firmado por la llave que dice contener (prueba de posesión).
    PtrLlave llavePublica(X509_REQ_get_pubkey(csr));
    if (!llavePublica || X509_REQ_verify(csr, llavePublica.get()) != 1) {
        throw ErrorAplicacion(400, "CSR_INVALIDO", "La solicitud de certificado (CSR) no es válida.",
                              openssl::ultimoError());
    }

    PtrX509 certificado(X509_new());
    X509_set_version(certificado.get(), 2);  // X.509 v3

    // Número de serie aleatorio de 159 bits (positivo, sin repetirse en la práctica).
    PtrBN serie(BN_new());
    BN_rand(serie.get(), 159, BN_RAND_TOP_ANY, BN_RAND_BOTTOM_ANY);
    BN_to_ASN1_INTEGER(serie.get(), X509_get_serialNumber(certificado.get()));

    X509_gmtime_adj(X509_getm_notBefore(certificado.get()), 0);
    X509_time_adj_ex(X509_getm_notAfter(certificado.get()), DIAS_VIGENCIA, 0, nullptr);

    X509_set_subject_name(certificado.get(), X509_REQ_get_subject_name(csr));
    X509_set_issuer_name(certificado.get(), nombreEmisor);
    X509_set_pubkey(certificado.get(), llavePublica.get());
    return certificado;
}

void FirmaElectronica::agregarExtension(X509* certificado, X509* emisor, int nid, const char* valor) const {
    X509V3_CTX contexto;
    X509V3_set_ctx_nodb(&contexto);
    X509V3_set_ctx(&contexto, emisor, certificado, nullptr, nullptr, 0);
    PtrExtension extension(X509V3_EXT_conf_nid(nullptr, &contexto, nid, valor));
    if (!extension || X509_add_ext(certificado, extension.get(), -1) != 1) {
        throw ErrorAplicacion(500, "ERROR_EXTENSION", "No se pudo agregar una extensión al certificado.",
                              openssl::ultimoError());
    }
}

void FirmaElectronica::firmarCertificado(X509* certificado, EVP_PKEY* llaveEmisor) const {
    if (X509_sign(certificado, llaveEmisor, EVP_sha512()) <= 0) {
        throw ErrorAplicacion(500, "ERROR_FIRMA_CERTIFICADO", "No se pudo firmar el certificado.",
                              openssl::ultimoError());
    }
}

}  // namespace firma
