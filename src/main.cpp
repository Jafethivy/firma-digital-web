#include <cstdlib>
#include <filesystem>
#include <iostream>

#include "ErrorAplicacion.hpp"
#include "web/Aplicacion.hpp"

int main(int argc, char* argv[]) {
    const int puerto = argc > 1 ? std::atoi(argv[1]) : 8080;
    const std::string host = std::getenv("FIRMA_HOST") != nullptr ? std::getenv("FIRMA_HOST") : "0.0.0.0";

    try {
        std::filesystem::create_directories("data");
        firma::Aplicacion aplicacion("data/firma_digital.db", "sql/esquema.sql", "public");
        aplicacion.iniciar(host, puerto);
    } catch (const firma::ErrorAplicacion& error) {
        std::cerr << "Error: " << error.what() << '\n';
        if (!error.getDetalle().empty()) {
            std::cerr << "Detalle: " << error.getDetalle() << '\n';
        }
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
