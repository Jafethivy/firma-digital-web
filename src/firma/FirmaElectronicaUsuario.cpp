#include "firma/FirmaElectronicaUsuario.hpp"

#include <cctype>

#include "ErrorAplicacion.hpp"

namespace firma {

FirmaElectronicaUsuario::FirmaElectronicaUsuario(const Titular& titular, const FirmaElectronicaAdmin& emisor)
    : FirmaElectronica(titular), emisor_(&emisor) {}

FirmaElectronicaUsuario::FirmaElectronicaUsuario(Certificado certificado, LlavePrivada llavePrivada)
    : FirmaElectronica(std::move(certificado), std::move(llavePrivada)) {}

PtrX509 FirmaElectronicaUsuario::firmarCSR(X509_REQ* csr) const {
    if (emisor_ == nullptr) {
        throw ErrorAplicacion(500, "SIN_EMISOR",
                              "No se indicó qué administrador debe firmar el certificado del usuario.");
    }
    return emisor_->emitirCertificadoPara(csr);
}

std::string FirmaElectronicaUsuario::getPrefijoArchivos() const {
    // Usa la parte local del correo (antes de la @) como prefijo: "jperez_llave_privada.pem"
    const std::string& correo = getTitular().getCorreo();
    std::string prefijo;
    for (char c : correo.substr(0, correo.find('@'))) {
        const auto u = static_cast<unsigned char>(c);
        prefijo.push_back(std::isalnum(u) ? static_cast<char>(std::tolower(u)) : '_');
    }
    return prefijo.empty() ? "usuario" : prefijo;
}

}  // namespace firma
