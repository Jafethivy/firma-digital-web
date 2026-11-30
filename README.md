# FirmaTec — Sistema web de firma digital interna (PKI)

Trabajo final de **Sistemas Operativos · Tema VI (Protección y Seguridad)**
Instituto Tecnológico de Tuxtla Gutiérrez.

**Portada del proyecto:** <https://jafethivy.github.io/firma-digital-web/>

Aplicación web escrita en **C++17** en la que un administrador actúa como
autoridad certificadora interna: firma los certificados X.509 de los usuarios,
los usuarios firman su solicitud de empleo con su llave privada (RSA + SHA-512)
y el administrador verifica cada solicitud de dos formas independientes
(firma del documento y cadena de confianza).

> Las llaves privadas **nunca** se guardan en el sistema: se generan en memoria,
> se entregan para su descarga y se descartan. Solo se guardan certificados y firmas.

## Requisitos

| Paquete | Ubuntu / Debian | Arch / CachyOS |
|---|---|---|
| Compilador C++17 y CMake | `build-essential cmake` | `base-devel cmake` |
| OpenSSL 3 (desarrollo) | `libssl-dev` | `openssl` |
| SQLite 3 (desarrollo) | `libsqlite3-dev` | `sqlite` |

Las bibliotecas de una sola cabecera ya vienen en `third_party/`:
[cpp-httplib](https://github.com/yhirose/cpp-httplib) (servidor HTTP) y
[nlohmann/json](https://github.com/nlohmann/json) (JSON). Ambas con licencia MIT.

## Compilar y ejecutar

```bash
cmake -S . -B build
cmake --build build -j
./firma_digital          # puerto 8080 por defecto
./firma_digital 9000     # u otro puerto
```

Abrir <http://localhost:8080>. La base de datos se crea sola en
`data/firma_digital.db` ejecutando `sql/esquema.sql` al arrancar.
Para empezar de cero basta con borrar la carpeta `data/`.

## Flujo de uso

1. **Panel de administrador**: generar llave privada, llave pública y certificado autofirmado (se descargan los 3 archivos).
2. **Panel de usuario**: el usuario captura sus datos y el administrador autoriza cargando su llave privada; se descargan los 3 archivos del usuario. Su certificado queda firmado por el administrador.
3. **Solicitud de empleo**: el usuario llena la solicitud, carga su llave privada (para firmar) y su certificado (se guarda con la solicitud).
4. **Revisión**: el administrador ve todas las solicitudes con dos verificaciones: *¿la firma es válida?* y *¿el certificado lo emitió el administrador?*

## Estructura

```
include/ src/
  crypto/     Certificado, LlavePrivada, utilidades RAII de OpenSSL
  firma/      FirmaElectronica (abstracta) → FirmaElectronicaAdmin, FirmaElectronicaUsuario
              ResultadoVerificacion (abstracta) → ResultadoFirma, ResultadoCadenaConfianza
  modelo/     Titular → Administrador, Usuario;  SolicitudEmpleo
  datos/      BaseDatos, Sentencia, Transaccion; Repositorio (abstracto) → 4 repositorios
  servicios/  ServicioCertificados, ServicioSolicitudes
  web/        Controlador (abstracto) → 3 controladores; Aplicacion
public/       Interfaz web (HTML, CSS, JS)
sql/          esquema.sql (script de la base de datos)
docs/         Diagrama EER (PNG, SVG y fuente Graphviz)
```

## API

| Método | Ruta | Descripción |
|---|---|---|
| GET | `/api/estado` | Administrador activo y contadores |
| POST | `/api/admin/generar` | Genera (o regenera con `confirmar=1`) las llaves del administrador |
| GET | `/api/usuarios/consultar?correo=` | ¿El usuario ya tiene certificado? |
| POST | `/api/usuarios/generar` | Genera las llaves del usuario (requiere `llave_admin`) |
| POST | `/api/solicitudes` | Firma y guarda una solicitud (requiere `llave_privada` y `certificado`) |
| GET | `/api/solicitudes` | Lista con ambas verificaciones |
| GET | `/api/solicitudes/{id}` | Detalle: cadena original, firma y certificado |

## Verificación independiente con OpenSSL

```bash
openssl verify -CAfile admin_certificado.crt usuario_certificado.crt
```
