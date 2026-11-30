#pragma once

#include <optional>
#include <string>
#include <vector>

#include "crypto/Certificado.hpp"
#include "modelo/SolicitudEmpleo.hpp"

namespace firma {

/** Una comprobación individual con su resultado y una explicación legible. */
class Comprobacion {
public:
    Comprobacion(std::string nombre, bool aprobada, std::string explicacion)
        : nombre_(std::move(nombre)), aprobada_(aprobada), explicacion_(std::move(explicacion)) {}

    const std::string& getNombre() const { return nombre_; }
    bool estaAprobada() const { return aprobada_; }
    const std::string& getExplicacion() const { return explicacion_; }

private:
    std::string nombre_;
    bool aprobada_;
    std::string explicacion_;
};

/**
 * Resultado de una verificación: un veredicto general más la lista de
 * comprobaciones que lo justifican. Clase base de los dos tipos de verificación.
 */
class ResultadoVerificacion {
public:
    virtual ~ResultadoVerificacion() = default;

    bool esValido() const;
    const std::vector<Comprobacion>& getComprobaciones() const { return comprobaciones_; }

    /** Título corto para la interfaz (ej. "Firma válida"). */
    virtual std::string getResumen() const = 0;

protected:
    void agregar(Comprobacion comprobacion) { comprobaciones_.push_back(std::move(comprobacion)); }

private:
    std::vector<Comprobacion> comprobaciones_;
};

/** Pregunta 1: ¿la firma de la solicitud es válida contra el certificado que la acompaña? */
class ResultadoFirma : public ResultadoVerificacion {
public:
    ResultadoFirma(const SolicitudEmpleo& solicitud, const Certificado& certificadoUsuario);
    std::string getResumen() const override;
};

/**
 * Pregunta 2: ¿ese certificado fue emitido por el administrador? (cadena de confianza)
 * Revisa la raíz, que el emisor sea el administrador y la vigencia.
 */
class ResultadoCadenaConfianza : public ResultadoVerificacion {
public:
    ResultadoCadenaConfianza(const Certificado& certificadoUsuario,
                             const std::optional<Certificado>& certificadoAdmin);
    std::string getResumen() const override;

private:
    bool hayAdministrador_;
};

}  // namespace firma
