#pragma once

#include <string>

#include "crypto/Certificado.hpp"
#include "crypto/RecursosOpenSSL.hpp"

namespace firma {

/**
 * Llave privada RSA. Solo vive en memoria mientras se usa: el sistema nunca
 * la escribe en disco ni en la base de datos. Al destruirse el objeto,
 * OpenSSL libera (y limpia) la memoria de la llave.
 */
class LlavePrivada {
public:
    /** Genera una llave RSA nueva del tamaño indicado (2048 bits en este sistema). */
    explicit LlavePrivada(int bits);

    /** Lee una llave en formato PEM cargada por el usuario. */
    explicit LlavePrivada(const std::string& pem);

    LlavePrivada(LlavePrivada&&) noexcept = default;
    LlavePrivada& operator=(LlavePrivada&&) noexcept = default;
    LlavePrivada(const LlavePrivada&) = delete;             // una llave privada no se duplica
    LlavePrivada& operator=(const LlavePrivada&) = delete;

    EVP_PKEY* get() const { return llave_.get(); }
    int getBits() const;

    std::string getPEM() const;
    std::string getLlavePublicaPEM() const;

    /** ¿Esta llave privada es la pareja de la llave pública que trae el certificado? */
    bool correspondeA(const Certificado& certificado) const;

    /** Firma la cadena original con SHA-512 y devuelve la firma en hexadecimal. */
    std::string firmarSHA512(const std::string& cadenaOriginal) const;

private:
    PtrLlave llave_;
};

}  // namespace firma
