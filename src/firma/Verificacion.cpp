#include "firma/Verificacion.hpp"

#include <algorithm>

#include "ErrorAplicacion.hpp"

namespace firma {

bool ResultadoVerificacion::esValido() const {
    return !comprobaciones_.empty() &&
           std::all_of(comprobaciones_.begin(), comprobaciones_.end(),
                       [](const Comprobacion& c) { return c.estaAprobada(); });
}

// ---------------------------------------------------------------------------

ResultadoFirma::ResultadoFirma(const SolicitudEmpleo& solicitud, const Certificado& certificadoUsuario) {
    // Se reconstruye la cadena a partir de los campos guardados: si alguien modificó
    // un dato de la solicitud en la base de datos, la firma ya no coincidirá.
    const std::string cadena = solicitud.construirCadenaOriginal();
    bool valida = false;
    std::string explicacion;
    try {
        valida = certificadoUsuario.verificarFirma(cadena, solicitud.getFirmaHex());
        explicacion = valida
                          ? "La firma SHA-512 coincide con los datos de la solicitud y con la llave pública "
                            "del certificado que la acompaña: el documento no fue alterado."
                          : "La firma NO coincide: los datos de la solicitud se modificaron después de "
                            "firmarse, o la firma se hizo con otra llave.";
    } catch (const ErrorAplicacion& error) {
        explicacion = std::string("No se pudo verificar la firma: ") + error.what();
    }
    agregar(Comprobacion("Firma del documento", valida, explicacion));
}

std::string ResultadoFirma::getResumen() const { return esValido() ? "Firma válida" : "Firma inválida"; }

// ---------------------------------------------------------------------------

ResultadoCadenaConfianza::ResultadoCadenaConfianza(const Certificado& certificadoUsuario,
                                                   const std::optional<Certificado>& certificadoAdmin)
    : hayAdministrador_(certificadoAdmin.has_value()) {
    if (!certificadoAdmin) {
        agregar(Comprobacion("Raíz de confianza", false,
                             "No hay un certificado de administrador generado, así que no hay contra qué "
                             "comparar."));
        return;
    }

    const bool raizValida = certificadoAdmin->esAutofirmado();
    agregar(Comprobacion("Raíz de confianza", raizValida,
                         raizValida ? "El certificado del administrador verifica correctamente como autofirmado."
                                    : "El certificado del administrador no verifica como autofirmado."));

    const bool emitido = certificadoUsuario.fueEmitidoPor(*certificadoAdmin);
    std::string explicacionEmisor;
    if (emitido) {
        explicacionEmisor = "La firma del certificado verifica con la llave pública del administrador actual.";
    } else if (certificadoUsuario.esAutofirmado()) {
        explicacionEmisor = "El certificado es autofirmado: nadie de la organización lo respalda.";
    } else if (certificadoUsuario.getEmisor() == certificadoAdmin->getSujeto()) {
        explicacionEmisor = "El certificado dice venir del administrador, pero su firma no verifica con la "
                            "llave actual. Probablemente fue emitido antes de que el administrador "
                            "regenerara su llave.";
    } else {
        explicacionEmisor = "El certificado fue emitido por otra entidad: " + certificadoUsuario.getEmisor();
    }
    agregar(Comprobacion("Emitido por el administrador", emitido, explicacionEmisor));

    const bool vigente = certificadoUsuario.estaVigente();
    agregar(Comprobacion("Vigencia", vigente,
                         vigente ? "Vigente hasta " + certificadoUsuario.getValidoHasta() + "."
                                 : "Fuera de vigencia (válido del " + certificadoUsuario.getValidoDesde() +
                                       " al " + certificadoUsuario.getValidoHasta() + ")."));
}

std::string ResultadoCadenaConfianza::getResumen() const {
    if (!hayAdministrador_) return "Sin administrador";
    return esValido() ? "Emitido por el administrador" : "No confiable";
}

}  // namespace firma
