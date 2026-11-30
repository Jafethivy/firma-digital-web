#include "modelo/Titular.hpp"

#include <algorithm>
#include <cctype>
#include <regex>
#include <vector>

#include "ErrorAplicacion.hpp"
#include "crypto/RecursosOpenSSL.hpp"

namespace firma {

namespace {

std::string recortar(const std::string& texto) {
    const auto inicio = texto.find_first_not_of(" \t\r\n");
    if (inicio == std::string::npos) {
        return "";
    }
    const auto fin = texto.find_last_not_of(" \t\r\n");
    return texto.substr(inicio, fin - inicio + 1);
}

void agregarCampo(X509_NAME* nombre, const char* campo, const std::string& valor) {
    if (valor.empty()) {
        return;
    }
    const int ok = X509_NAME_add_entry_by_txt(nombre, campo, MBSTRING_UTF8,
                                              reinterpret_cast<const unsigned char*>(valor.c_str()),
                                              -1, -1, 0);
    if (ok != 1) {
        throw ErrorAplicacion(400, "DATO_INVALIDO",
                              std::string("El valor del campo ") + campo +
                                  " no se puede usar en un certificado.",
                              openssl::ultimoError());
    }
}

std::string leerCampo(const X509_NAME* nombre, int nid) {
    const int indice = X509_NAME_get_index_by_NID(nombre, nid, -1);
    if (indice < 0) {
        return "";
    }
    const X509_NAME_ENTRY* entrada = X509_NAME_get_entry(nombre, indice);
    const ASN1_STRING* dato = X509_NAME_ENTRY_get_data(entrada);
    unsigned char* utf8 = nullptr;
    const int longitud = ASN1_STRING_to_UTF8(&utf8, dato);
    if (longitud < 0) {
        return "";
    }
    std::string resultado(reinterpret_cast<char*>(utf8), static_cast<std::size_t>(longitud));
    OPENSSL_free(utf8);
    return resultado;
}

}  // namespace

Titular::Titular()
    : organizacion_("Instituto Tecnológico de Tuxtla Gutiérrez"),
      localidad_("Tuxtla Gutierrez"),
      estado_("Chiapas"),
      pais_("MX") {}

void Titular::setNombreComun(const std::string& valor) { nombreComun_ = recortar(valor); }
void Titular::setOrganizacion(const std::string& valor) { organizacion_ = recortar(valor); }
void Titular::setUnidadOrganizacional(const std::string& valor) { unidadOrganizacional_ = recortar(valor); }
void Titular::setLocalidad(const std::string& valor) { localidad_ = recortar(valor); }
void Titular::setEstado(const std::string& valor) { estado_ = recortar(valor); }

void Titular::setCorreo(const std::string& valor) {
    correo_ = recortar(valor);
    std::transform(correo_.begin(), correo_.end(), correo_.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
}

void Titular::setPais(const std::string& valor) {
    pais_ = recortar(valor);
    std::transform(pais_.begin(), pais_.end(), pais_.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
}

void Titular::copiarIdentidadDe(const Titular& otro) {
    nombreComun_ = otro.nombreComun_;
    correo_ = otro.correo_;
    organizacion_ = otro.organizacion_;
    unidadOrganizacional_ = otro.unidadOrganizacional_;
    localidad_ = otro.localidad_;
    estado_ = otro.estado_;
    pais_ = otro.pais_;
}

void Titular::validar() const {
    std::vector<std::string> faltantes;
    if (nombreComun_.empty()) faltantes.push_back("nombre completo");
    if (correo_.empty()) faltantes.push_back("correo electrónico");
    if (organizacion_.empty()) faltantes.push_back("organización");
    if (unidadOrganizacional_.empty()) faltantes.push_back("área o departamento");
    if (localidad_.empty()) faltantes.push_back("ciudad");
    if (estado_.empty()) faltantes.push_back("estado");
    if (pais_.empty()) faltantes.push_back("país");

    if (!faltantes.empty()) {
        std::string lista;
        for (std::size_t i = 0; i < faltantes.size(); ++i) {
            lista += (i == 0 ? "" : (i + 1 == faltantes.size() ? " y " : ", ")) + faltantes[i];
        }
        throw ErrorAplicacion(400, "DATOS_INCOMPLETOS", "Faltan datos por llenar: " + lista + ".");
    }

    static const std::regex patronCorreo(R"(^[^@\s]+@[^@\s]+\.[^@\s]+$)");
    if (!std::regex_match(correo_, patronCorreo)) {
        throw ErrorAplicacion(400, "CORREO_INVALIDO",
                              "El correo «" + correo_ + "» no parece válido. Ejemplo: nombre@tuxtla.tecnm.mx");
    }

    static const std::regex patronPais("^[A-Z]{2}$");
    if (!std::regex_match(pais_, patronPais)) {
        throw ErrorAplicacion(400, "PAIS_INVALIDO",
                              "El país debe escribirse con el código de dos letras (por ejemplo, MX).");
    }

    if (nombreComun_.size() > 64) {
        throw ErrorAplicacion(400, "NOMBRE_LARGO",
                              "El nombre es demasiado largo para un certificado (máximo 64 caracteres).");
    }
}

void Titular::escribirEn(X509_NAME* nombre) const {
    agregarCampo(nombre, "C", pais_);
    agregarCampo(nombre, "ST", estado_);
    agregarCampo(nombre, "L", localidad_);
    agregarCampo(nombre, "O", organizacion_);
    agregarCampo(nombre, "OU", unidadOrganizacional_);
    agregarCampo(nombre, "CN", nombreComun_);
    agregarCampo(nombre, "emailAddress", correo_);
}

void Titular::leerDe(const X509_NAME* nombre) {
    pais_ = leerCampo(nombre, NID_countryName);
    estado_ = leerCampo(nombre, NID_stateOrProvinceName);
    localidad_ = leerCampo(nombre, NID_localityName);
    organizacion_ = leerCampo(nombre, NID_organizationName);
    unidadOrganizacional_ = leerCampo(nombre, NID_organizationalUnitName);
    nombreComun_ = leerCampo(nombre, NID_commonName);
    correo_ = leerCampo(nombre, NID_pkcs9_emailAddress);
}

}  // namespace firma
