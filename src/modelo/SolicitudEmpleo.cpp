#include "modelo/SolicitudEmpleo.hpp"

#include <algorithm>
#include <cctype>
#include <vector>

#include "ErrorAplicacion.hpp"

namespace firma {

namespace {

/** Quita espacios al inicio y al final y unifica los saltos de línea a "\n". */
std::string normalizar(const std::string& texto) {
    std::string limpio;
    limpio.reserve(texto.size());
    for (std::size_t i = 0; i < texto.size(); ++i) {
        if (texto[i] == '\r') {
            if (i + 1 < texto.size() && texto[i + 1] == '\n') continue;
            limpio.push_back('\n');
        } else {
            limpio.push_back(texto[i]);
        }
    }
    const auto inicio = limpio.find_first_not_of(" \t\n");
    if (inicio == std::string::npos) return "";
    const auto fin = limpio.find_last_not_of(" \t\n");
    return limpio.substr(inicio, fin - inicio + 1);
}

}  // namespace

void SolicitudEmpleo::setNombreCompleto(const std::string& valor) { nombreCompleto_ = normalizar(valor); }
void SolicitudEmpleo::setTelefono(const std::string& valor) { telefono_ = normalizar(valor); }
void SolicitudEmpleo::setPuesto(const std::string& valor) { puesto_ = normalizar(valor); }
void SolicitudEmpleo::setEscolaridad(const std::string& valor) { escolaridad_ = normalizar(valor); }
void SolicitudEmpleo::setMotivacion(const std::string& valor) { motivacion_ = normalizar(valor); }

void SolicitudEmpleo::setCorreo(const std::string& valor) {
    correo_ = normalizar(valor);
    std::transform(correo_.begin(), correo_.end(), correo_.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
}

void SolicitudEmpleo::setAniosExperiencia(int valor) {
    if (valor < 0 || valor > 60) {
        throw ErrorAplicacion(400, "EXPERIENCIA_INVALIDA", "Los años de experiencia deben estar entre 0 y 60.");
    }
    aniosExperiencia_ = valor;
}

void SolicitudEmpleo::validar() const {
    std::vector<std::string> faltantes;
    if (nombreCompleto_.empty()) faltantes.push_back("nombre completo");
    if (correo_.empty()) faltantes.push_back("correo");
    if (telefono_.empty()) faltantes.push_back("teléfono");
    if (puesto_.empty()) faltantes.push_back("puesto solicitado");
    if (escolaridad_.empty()) faltantes.push_back("escolaridad");
    if (motivacion_.empty()) faltantes.push_back("motivo de la solicitud");
    if (!faltantes.empty()) {
        std::string lista;
        for (std::size_t i = 0; i < faltantes.size(); ++i) {
            lista += (i == 0 ? "" : ", ") + faltantes[i];
        }
        throw ErrorAplicacion(400, "DATOS_INCOMPLETOS", "Completa los campos de la solicitud: " + lista + ".");
    }

    const std::string campos[] = {nombreCompleto_, correo_, telefono_, puesto_, escolaridad_, motivacion_};
    for (const std::string& campo : campos) {
        if (campo.find('|') != std::string::npos) {
            throw ErrorAplicacion(400, "CARACTER_NO_PERMITIDO",
                                  "No uses el carácter «|» en la solicitud: el sistema lo reserva como "
                                  "separador de la cadena original que se firma.");
        }
    }
    if (motivacion_.size() > 2000) {
        throw ErrorAplicacion(400, "TEXTO_LARGO", "El motivo de la solicitud no debe pasar de 2000 caracteres.");
    }
}

std::string SolicitudEmpleo::construirCadenaOriginal() const {
    return std::string("||") + VERSION_FORMATO + "|" + fechaEnvio_ + "|" + nombreCompleto_ + "|" + correo_ +
           "|" + telefono_ + "|" + puesto_ + "|" + escolaridad_ + "|" + std::to_string(aniosExperiencia_) +
           "|" + motivacion_ + "||";
}

}  // namespace firma
