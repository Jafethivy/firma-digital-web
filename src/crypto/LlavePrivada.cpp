#include "crypto/LlavePrivada.hpp"

#include <openssl/pem.h>
#include <openssl/rsa.h>

#include <vector>

#include "ErrorAplicacion.hpp"

namespace firma {

namespace {

// Si alguien sube una llave cifrada con contraseña, OpenSSL intentaría pedirla
// por la terminal del servidor. Este callback lo evita y hace que la lectura falle.
int sinContrasena(char*, int, int, void*) { return 0; }

}  // namespace

LlavePrivada::LlavePrivada(int bits) : llave_(EVP_RSA_gen(static_cast<unsigned int>(bits))) {
    if (!llave_) {
        throw ErrorAplicacion(500, "ERROR_GENERAR_LLAVE", "No se pudo generar la llave RSA.",
                              openssl::ultimoError());
    }
}

LlavePrivada::LlavePrivada(const std::string& pem) {
    PtrBIO bio = openssl::bioDesdeTexto(pem);
    llave_.reset(PEM_read_bio_PrivateKey(bio.get(), nullptr, sinContrasena, nullptr));
    if (!llave_) {
        throw ErrorAplicacion(400, "LLAVE_INVALIDA",
                              "El archivo cargado no es una llave privada válida. Debe ser el archivo "
                              "«..._llave_privada.pem» que se descargó al generar las llaves.",
                              openssl::ultimoError());
    }
    if (EVP_PKEY_get_base_id(llave_.get()) != EVP_PKEY_RSA) {
        throw ErrorAplicacion(400, "LLAVE_NO_RSA", "La llave privada debe ser de tipo RSA.");
    }
}

int LlavePrivada::getBits() const { return EVP_PKEY_get_bits(llave_.get()); }

std::string LlavePrivada::getPEM() const {
    PtrBIO bio = openssl::bioEnMemoria();
    PEM_write_bio_PrivateKey(bio.get(), llave_.get(), nullptr, nullptr, 0, nullptr, nullptr);
    return openssl::leerBIO(bio.get());
}

std::string LlavePrivada::getLlavePublicaPEM() const {
    PtrBIO bio = openssl::bioEnMemoria();
    PEM_write_bio_PUBKEY(bio.get(), llave_.get());
    return openssl::leerBIO(bio.get());
}

bool LlavePrivada::correspondeA(const Certificado& certificado) const {
    const bool corresponde = X509_check_private_key(certificado.get(), llave_.get()) == 1;
    if (!corresponde) {
        openssl::ultimoError();
    }
    return corresponde;
}

std::string LlavePrivada::firmarSHA512(const std::string& cadenaOriginal) const {
    PtrContextoMD contexto(EVP_MD_CTX_new());
    if (!contexto || EVP_DigestSignInit(contexto.get(), nullptr, EVP_sha512(), nullptr, llave_.get()) != 1) {
        throw ErrorAplicacion(500, "ERROR_FIRMA", "No se pudo preparar la firma del documento.",
                              openssl::ultimoError());
    }
    const auto* datos = reinterpret_cast<const unsigned char*>(cadenaOriginal.data());
    std::size_t longitud = 0;
    if (EVP_DigestSign(contexto.get(), nullptr, &longitud, datos, cadenaOriginal.size()) != 1) {
        throw ErrorAplicacion(500, "ERROR_FIRMA", "No se pudo calcular la firma.", openssl::ultimoError());
    }
    std::vector<unsigned char> firma(longitud);
    if (EVP_DigestSign(contexto.get(), firma.data(), &longitud, datos, cadenaOriginal.size()) != 1) {
        throw ErrorAplicacion(500, "ERROR_FIRMA", "No se pudo calcular la firma.", openssl::ultimoError());
    }
    return openssl::aHexadecimal(firma.data(), longitud);
}

}  // namespace firma
