#include "crypto/RecursosOpenSSL.hpp"

#include <openssl/crypto.h>
#include <openssl/err.h>

#include <cctype>

#include "ErrorAplicacion.hpp"

namespace firma::openssl {

PtrBIO bioDesdeTexto(const std::string& texto) {
    PtrBIO bio(BIO_new_mem_buf(texto.data(), static_cast<int>(texto.size())));
    if (!bio) {
        throw ErrorAplicacion(500, "ERROR_INTERNO", "No se pudo preparar la lectura del archivo.",
                              ultimoError());
    }
    return bio;
}

PtrBIO bioEnMemoria() {
    PtrBIO bio(BIO_new(BIO_s_mem()));
    if (!bio) {
        throw ErrorAplicacion(500, "ERROR_INTERNO", "No se pudo reservar memoria para OpenSSL.",
                              ultimoError());
    }
    return bio;
}

std::string leerBIO(BIO* bio) {
    char* datos = nullptr;
    const long longitud = BIO_get_mem_data(bio, &datos);
    if (longitud <= 0 || datos == nullptr) {
        return "";
    }
    return std::string(datos, static_cast<std::size_t>(longitud));
}

std::string ultimoError() {
    const unsigned long codigo = ERR_get_error();
    if (codigo == 0) {
        return "sin detalle de OpenSSL";
    }
    char buffer[256];
    ERR_error_string_n(codigo, buffer, sizeof(buffer));
    ERR_clear_error();
    return buffer;
}

std::string aHexadecimal(const unsigned char* datos, std::size_t longitud) {
    static const char* const digitos = "0123456789abcdef";
    std::string resultado;
    resultado.reserve(longitud * 2);
    for (std::size_t i = 0; i < longitud; ++i) {
        resultado.push_back(digitos[datos[i] >> 4]);
        resultado.push_back(digitos[datos[i] & 0x0F]);
    }
    return resultado;
}

std::vector<unsigned char> desdeHexadecimal(const std::string& hex) {
    auto valor = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        return -1;
    };
    if (hex.size() % 2 != 0) {
        throw ErrorAplicacion(400, "FIRMA_MAL_FORMADA",
                              "La firma no tiene un formato hexadecimal válido (longitud impar).");
    }
    std::vector<unsigned char> bytes;
    bytes.reserve(hex.size() / 2);
    for (std::size_t i = 0; i < hex.size(); i += 2) {
        const int alto = valor(hex[i]);
        const int bajo = valor(hex[i + 1]);
        if (alto < 0 || bajo < 0) {
            throw ErrorAplicacion(400, "FIRMA_MAL_FORMADA",
                                  "La firma contiene caracteres que no son hexadecimales.");
        }
        bytes.push_back(static_cast<unsigned char>((alto << 4) | bajo));
    }
    return bytes;
}

void borrarSeguro(std::string& texto) {
    if (!texto.empty()) {
        OPENSSL_cleanse(texto.data(), texto.size());
        texto.clear();
    }
}

}  // namespace firma::openssl
