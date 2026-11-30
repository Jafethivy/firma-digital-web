#pragma once

#include <openssl/bio.h>
#include <openssl/bn.h>
#include <openssl/evp.h>
#include <openssl/x509.h>

#include <memory>
#include <string>
#include <vector>

namespace firma {

/**
 * Liberador genérico para usar estructuras de OpenSSL con std::unique_ptr.
 * Así ningún objeto de OpenSSL queda sin liberar aunque ocurra una excepción.
 */
template <auto FuncionLiberar>
struct Liberador {
    template <typename T>
    void operator()(T* puntero) const {
        if (puntero != nullptr) {
            FuncionLiberar(puntero);
        }
    }
};

using PtrLlave = std::unique_ptr<EVP_PKEY, Liberador<EVP_PKEY_free>>;
using PtrX509 = std::unique_ptr<X509, Liberador<X509_free>>;
using PtrCSR = std::unique_ptr<X509_REQ, Liberador<X509_REQ_free>>;
using PtrBIO = std::unique_ptr<BIO, Liberador<BIO_free_all>>;
using PtrBN = std::unique_ptr<BIGNUM, Liberador<BN_free>>;
using PtrContextoMD = std::unique_ptr<EVP_MD_CTX, Liberador<EVP_MD_CTX_free>>;
using PtrExtension = std::unique_ptr<X509_EXTENSION, Liberador<X509_EXTENSION_free>>;

namespace openssl {

/** Crea un BIO de solo lectura sobre un texto (por ejemplo, un PEM recibido). */
PtrBIO bioDesdeTexto(const std::string& texto);

/** Crea un BIO en memoria vacío para escribir. */
PtrBIO bioEnMemoria();

/** Devuelve todo el contenido escrito en un BIO de memoria. */
std::string leerBIO(BIO* bio);

/** Texto del último error de OpenSSL (para el detalle técnico de un error). */
std::string ultimoError();

/** Convierte bytes a hexadecimal en minúsculas (equivalente a bin2hex de PHP). */
std::string aHexadecimal(const unsigned char* datos, std::size_t longitud);

/** Convierte hexadecimal a bytes. Lanza ErrorAplicacion si el texto no es hexadecimal. */
std::vector<unsigned char> desdeHexadecimal(const std::string& hex);

/** Borra de forma segura el contenido de una cadena (por ejemplo, un PEM de llave privada). */
void borrarSeguro(std::string& texto);

}  // namespace openssl
}  // namespace firma
