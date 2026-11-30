#pragma once

#include <sqlite3.h>

#include <cstdint>
#include <mutex>
#include <string>

namespace firma {

/** Sentencia preparada de SQLite (RAII). Evita inyección SQL al usar parámetros. */
class Sentencia {
public:
    Sentencia(sqlite3* conexion, const std::string& sql);
    ~Sentencia();

    Sentencia(const Sentencia&) = delete;
    Sentencia& operator=(const Sentencia&) = delete;

    Sentencia& enlazar(int indice, const std::string& valor);
    Sentencia& enlazar(int indice, std::int64_t valor);
    Sentencia& enlazarNuloSiCero(int indice, std::int64_t valor);

    /** Avanza a la siguiente fila. Devuelve false cuando ya no hay filas. */
    bool siguiente();

    /** Ejecuta una sentencia que no devuelve filas (INSERT, UPDATE, ...). */
    void ejecutar();

    std::string texto(int columna) const;
    std::int64_t entero(int columna) const;

private:
    sqlite3* conexion_;
    sqlite3_stmt* sentencia_ = nullptr;
};

/** Conexión a la base de datos SQLite. */
class BaseDatos {
public:
    explicit BaseDatos(const std::string& rutaArchivo);
    ~BaseDatos();

    BaseDatos(const BaseDatos&) = delete;
    BaseDatos& operator=(const BaseDatos&) = delete;

    /** Ejecuta un script completo (por ejemplo, sql/esquema.sql). */
    void ejecutarScript(const std::string& sql);

    Sentencia preparar(const std::string& sql) const { return Sentencia(conexion_, sql); }
    std::int64_t ultimoIdInsertado() const { return sqlite3_last_insert_rowid(conexion_); }

    /** El servidor atiende peticiones en varios hilos: este mutex serializa el acceso. */
    std::recursive_mutex& getCandado() { return candado_; }

private:
    sqlite3* conexion_ = nullptr;
    std::recursive_mutex candado_;
};

/**
 * Transacción RAII: si el bloque termina sin llamar a confirmar() (por ejemplo,
 * porque se lanzó una excepción), se hace ROLLBACK automáticamente.
 */
class Transaccion {
public:
    explicit Transaccion(BaseDatos& baseDatos);
    ~Transaccion();
    void confirmar();

private:
    BaseDatos& baseDatos_;
    std::lock_guard<std::recursive_mutex> bloqueo_;
    bool confirmada_ = false;
};

}  // namespace firma
