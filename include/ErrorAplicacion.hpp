#pragma once

#include <stdexcept>
#include <string>

namespace firma {

/**
 * Error con un mensaje pensado para mostrarse al usuario final.
 * Además del mensaje, guarda el código HTTP con el que debe responderse
 * y un código corto que la interfaz puede usar para decidir qué hacer
 * (por ejemplo, pedir confirmación antes de regenerar).
 */
class ErrorAplicacion : public std::runtime_error {
public:
    ErrorAplicacion(int estadoHttp, std::string codigo, const std::string& mensaje,
                    std::string detalle = "")
        : std::runtime_error(mensaje),
          estadoHttp_(estadoHttp),
          codigo_(std::move(codigo)),
          detalle_(std::move(detalle)) {}

    int getEstadoHttp() const { return estadoHttp_; }
    const std::string& getCodigo() const { return codigo_; }
    const std::string& getDetalle() const { return detalle_; }

private:
    int estadoHttp_;
    std::string codigo_;
    std::string detalle_;
};

}  // namespace firma
