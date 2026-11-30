#include "crypto/Certificado.hpp"

#include <openssl/asn1.h>
#include <openssl/pem.h>
#include <openssl/x509v3.h>

#include <cstdio>
#include <ctime>
#include <vector>

#include "ErrorAplicacion.hpp"

namespace firma {

namespace {

std::string nombreEnTexto(const X509_NAME* nombre) {
    PtrBIO bio = openssl::bioEnMemoria();
    X509_NAME_print_ex(bio.get(), nombre, 0, XN_FLAG_RFC2253 & ~ASN1_STRFLGS_ESC_MSB);
    return openssl::leerBIO(bio.get());
}

std::string fechaEnTexto(const ASN1_TIME* tiempo) {
    std::tm fecha{};
    if (ASN1_TIME_to_tm(tiempo, &fecha) != 1) {
        return "";
    }
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%04d-%02d-%02d %02d:%02d:%02d UTC", fecha.tm_year + 1900,
                  fecha.tm_mon + 1, fecha.tm_mday, fecha.tm_hour, fecha.tm_min, fecha.tm_sec);
    return buffer;
}

}  // namespace

Certificado::Certificado(const std::string& pem) {
    PtrBIO bio = openssl::bioDesdeTexto(pem);
    x509_.reset(PEM_read_bio_X509(bio.get(), nullptr, nullptr, nullptr));
    if (!x509_) {
        throw ErrorAplicacion(400, "CERTIFICADO_INVALIDO",
                              "El archivo cargado no es un certificado válido. Asegúrate de subir el "
                              "archivo «..._certificado.crt» que se descargó al generar tus llaves.",
                              openssl::ultimoError());
    }
}

Certificado::Certificado(PtrX509 x509) : x509_(std::move(x509)) {
    if (!x509_) {
        throw ErrorAplicacion(500, "ERROR_INTERNO", "Se intentó crear un certificado vacío.");
    }
}

Certificado::Certificado(const Certificado& otro) : x509_(X509_dup(otro.x509_.get())) {}

Certificado& Certificado::operator=(const Certificado& otro) {
    if (this != &otro) {
        x509_.reset(X509_dup(otro.x509_.get()));
    }
    return *this;
}

std::string Certificado::getPEM() const {
    PtrBIO bio = openssl::bioEnMemoria();
    PEM_write_bio_X509(bio.get(), x509_.get());
    return openssl::leerBIO(bio.get());
}

std::string Certificado::getLlavePublicaPEM() const {
    PtrBIO bio = openssl::bioEnMemoria();
    PEM_write_bio_PUBKEY(bio.get(), X509_get0_pubkey(x509_.get()));
    return openssl::leerBIO(bio.get());
}

std::string Certificado::getSujeto() const { return nombreEnTexto(X509_get_subject_name(x509_.get())); }

std::string Certificado::getEmisor() const { return nombreEnTexto(X509_get_issuer_name(x509_.get())); }

Titular Certificado::getTitular() const {
    Titular titular;
    titular.leerDe(X509_get_subject_name(x509_.get()));
    return titular;
}

std::string Certificado::getNumeroSerie() const {
    PtrBN numero(ASN1_INTEGER_to_BN(X509_get0_serialNumber(x509_.get()), nullptr));
    if (!numero) {
        return "";
    }
    char* hex = BN_bn2hex(numero.get());
    std::string resultado = hex != nullptr ? hex : "";
    OPENSSL_free(hex);
    return resultado;
}

std::string Certificado::getValidoDesde() const { return fechaEnTexto(X509_get0_notBefore(x509_.get())); }

std::string Certificado::getValidoHasta() const { return fechaEnTexto(X509_get0_notAfter(x509_.get())); }

std::string Certificado::getHuellaSHA256() const {
    unsigned char resumen[EVP_MAX_MD_SIZE];
    unsigned int longitud = 0;
    X509_digest(x509_.get(), EVP_sha256(), resumen, &longitud);
    return openssl::aHexadecimal(resumen, longitud);
}

bool Certificado::esAutofirmado() const {
    X509* propio = x509_.get();
    if (X509_check_issued(propio, propio) != X509_V_OK) {
        return false;
    }
    return X509_verify(propio, X509_get0_pubkey(propio)) == 1;
}

bool Certificado::fueEmitidoPor(const Certificado& emisor) const {
    if (X509_check_issued(emisor.get(), x509_.get()) != X509_V_OK) {
        return false;
    }
    return X509_verify(x509_.get(), X509_get0_pubkey(emisor.get())) == 1;
}

bool Certificado::estaVigente() const {
    const bool yaInicio = X509_cmp_current_time(X509_get0_notBefore(x509_.get())) < 0;
    const bool noHaVencido = X509_cmp_current_time(X509_get0_notAfter(x509_.get())) > 0;
    return yaInicio && noHaVencido;
}

bool Certificado::verificarFirma(const std::string& cadenaOriginal, const std::string& firmaHex) const {
    const std::vector<unsigned char> firma = openssl::desdeHexadecimal(firmaHex);

    PtrContextoMD contexto(EVP_MD_CTX_new());
    if (!contexto ||
        EVP_DigestVerifyInit(contexto.get(), nullptr, EVP_sha512(), nullptr,
                             X509_get0_pubkey(x509_.get())) != 1) {
        throw ErrorAplicacion(500, "ERROR_VERIFICACION", "No se pudo preparar la verificación de la firma.",
                              openssl::ultimoError());
    }
    const int resultado = EVP_DigestVerify(contexto.get(), firma.data(), firma.size(),
                                           reinterpret_cast<const unsigned char*>(cadenaOriginal.data()),
                                           cadenaOriginal.size());
    if (resultado != 1) {
        openssl::ultimoError();  // limpia la cola de errores: una firma inválida no es un fallo del sistema
    }
    return resultado == 1;
}

}  // namespace firma
