#include "datos/BaseDatos.hpp"

#include "ErrorAplicacion.hpp"

namespace firma {

Sentencia::Sentencia(sqlite3* conexion, const std::string& sql) : conexion_(conexion) {
    if (sqlite3_prepare_v2(conexion_, sql.c_str(), -1, &sentencia_, nullptr) != SQLITE_OK) {
        throw ErrorAplicacion(500, "ERROR_BD", "Error interno al consultar la base de datos.",
                              sqlite3_errmsg(conexion_));
    }
}

Sentencia::~Sentencia() { sqlite3_finalize(sentencia_); }

Sentencia& Sentencia::enlazar(int indice, const std::string& valor) {
    sqlite3_bind_text(sentencia_, indice, valor.c_str(), static_cast<int>(valor.size()), SQLITE_TRANSIENT);
    return *this;
}

Sentencia& Sentencia::enlazar(int indice, std::int64_t valor) {
    sqlite3_bind_int64(sentencia_, indice, valor);
    return *this;
}

Sentencia& Sentencia::enlazarNuloSiCero(int indice, std::int64_t valor) {
    if (valor == 0) {
        sqlite3_bind_null(sentencia_, indice);
    } else {
        sqlite3_bind_int64(sentencia_, indice, valor);
    }
    return *this;
}

bool Sentencia::siguiente() {
    const int resultado = sqlite3_step(sentencia_);
    if (resultado == SQLITE_ROW) return true;
    if (resultado == SQLITE_DONE) return false;
    throw ErrorAplicacion(500, "ERROR_BD", "Error interno al guardar o leer datos.", sqlite3_errmsg(conexion_));
}

void Sentencia::ejecutar() {
    while (siguiente()) {
    }
}

std::string Sentencia::texto(int columna) const {
    const unsigned char* valor = sqlite3_column_text(sentencia_, columna);
    return valor != nullptr ? reinterpret_cast<const char*>(valor) : "";
}

std::int64_t Sentencia::entero(int columna) const { return sqlite3_column_int64(sentencia_, columna); }

// ---------------------------------------------------------------------------

BaseDatos::BaseDatos(const std::string& rutaArchivo) {
    if (sqlite3_open(rutaArchivo.c_str(), &conexion_) != SQLITE_OK) {
        const std::string detalle = conexion_ != nullptr ? sqlite3_errmsg(conexion_) : "";
        sqlite3_close(conexion_);
        throw ErrorAplicacion(500, "ERROR_BD", "No se pudo abrir la base de datos " + rutaArchivo, detalle);
    }
    sqlite3_busy_timeout(conexion_, 3000);
    ejecutarScript("PRAGMA foreign_keys = ON;");
}

BaseDatos::~BaseDatos() { sqlite3_close(conexion_); }

void BaseDatos::ejecutarScript(const std::string& sql) {
    std::lock_guard<std::recursive_mutex> bloqueo(candado_);
    char* error = nullptr;
    if (sqlite3_exec(conexion_, sql.c_str(), nullptr, nullptr, &error) != SQLITE_OK) {
        const std::string detalle = error != nullptr ? error : "";
        sqlite3_free(error);
        throw ErrorAplicacion(500, "ERROR_BD", "Error al ejecutar SQL.", detalle);
    }
}

// ---------------------------------------------------------------------------

Transaccion::Transaccion(BaseDatos& baseDatos) : baseDatos_(baseDatos), bloqueo_(baseDatos.getCandado()) {
    baseDatos_.ejecutarScript("BEGIN IMMEDIATE;");
}

Transaccion::~Transaccion() {
    if (!confirmada_) {
        try {
            baseDatos_.ejecutarScript("ROLLBACK;");
        } catch (...) {
            // Un destructor no debe lanzar excepciones.
        }
    }
}

void Transaccion::confirmar() {
    baseDatos_.ejecutarScript("COMMIT;");
    confirmada_ = true;
}

}  // namespace firma
