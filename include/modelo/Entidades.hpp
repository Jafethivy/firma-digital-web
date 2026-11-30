#pragma once

#include <cstdint>
#include <string>

#include "modelo/Titular.hpp"

namespace firma {

/** Registro de un administrador (raíz). Nunca contiene su llave privada. */
class Administrador : public Titular {
public:
    std::int64_t getId() const { return id_; }
    std::int64_t getCertificadoId() const { return certificadoId_; }
    const std::string& getCertificadoPEM() const { return certificadoPEM_; }
    const std::string& getCreadoEn() const { return creadoEn_; }
    bool estaActivo() const { return activo_; }

    void setId(std::int64_t valor) { id_ = valor; }
    void setCertificadoId(std::int64_t valor) { certificadoId_ = valor; }
    void setCertificadoPEM(const std::string& valor) { certificadoPEM_ = valor; }
    void setCreadoEn(const std::string& valor) { creadoEn_ = valor; }
    void setActivo(bool valor) { activo_ = valor; }

private:
    std::int64_t id_ = 0;
    std::int64_t certificadoId_ = 0;
    std::string certificadoPEM_;
    std::string creadoEn_;
    bool activo_ = true;
};

/** Registro de un usuario. Tampoco contiene su llave privada. */
class Usuario : public Titular {
public:
    std::int64_t getId() const { return id_; }
    const std::string& getCreadoEn() const { return creadoEn_; }
    std::int64_t getCertificadoVigenteId() const { return certificadoVigenteId_; }

    void setId(std::int64_t valor) { id_ = valor; }
    void setCreadoEn(const std::string& valor) { creadoEn_ = valor; }
    void setCertificadoVigenteId(std::int64_t valor) { certificadoVigenteId_ = valor; }

private:
    std::int64_t id_ = 0;
    std::string creadoEn_;
    std::int64_t certificadoVigenteId_ = 0;  // 0 = sin certificado vigente
};

}  // namespace firma
