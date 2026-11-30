-- =====================================================================
--  Sistema de Firma Digital Interna (PKI) — Script de creación de la BD
--  Motor: SQLite 3 (el archivo de BD se crea en data/firma_digital.db)
--  Regla de diseño: NINGUNA tabla tiene columnas para llaves privadas.
--  Solo se guardan certificados (información pública) y firmas.
-- =====================================================================

PRAGMA foreign_keys = ON;

-- ---------------------------------------------------------------------
--  CERTIFICADO: todos los certificados X.509 que conoce el sistema
--  (del administrador, emitidos a usuarios o cargados con una solicitud).
--  Se identifican de forma única por su huella SHA-256.
-- ---------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS certificado (
    id              INTEGER PRIMARY KEY AUTOINCREMENT,
    numero_serie    TEXT    NOT NULL,
    huella_sha256   TEXT    NOT NULL UNIQUE CHECK (length(huella_sha256) = 64),
    sujeto          TEXT    NOT NULL,
    emisor          TEXT    NOT NULL,
    valido_desde    TEXT    NOT NULL,
    valido_hasta    TEXT    NOT NULL,
    es_autofirmado  INTEGER NOT NULL DEFAULT 0 CHECK (es_autofirmado IN (0, 1)),
    contenido_pem   TEXT    NOT NULL CHECK (contenido_pem LIKE '-----BEGIN CERTIFICATE-----%'),
    registrado_en   TEXT    NOT NULL DEFAULT (datetime('now', 'localtime'))
);

-- ---------------------------------------------------------------------
--  ADMINISTRADOR: autoridad certificadora (raíz). Cada vez que el
--  administrador regenera su llave se crea un registro nuevo y el
--  anterior queda inactivo (historial). Solo puede haber UNO activo.
-- ---------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS administrador (
    id                     INTEGER PRIMARY KEY AUTOINCREMENT,
    nombre_comun           TEXT    NOT NULL,
    correo                 TEXT    NOT NULL,
    organizacion           TEXT    NOT NULL,
    unidad_organizacional  TEXT    NOT NULL,
    localidad              TEXT    NOT NULL,
    estado                 TEXT    NOT NULL,
    pais                   TEXT    NOT NULL CHECK (length(pais) = 2),
    certificado_id         INTEGER NOT NULL UNIQUE,
    activo                 INTEGER NOT NULL DEFAULT 1 CHECK (activo IN (0, 1)),
    creado_en              TEXT    NOT NULL DEFAULT (datetime('now', 'localtime')),
    reemplazado_en         TEXT,
    FOREIGN KEY (certificado_id) REFERENCES certificado (id)
        ON UPDATE CASCADE ON DELETE RESTRICT
);

CREATE UNIQUE INDEX IF NOT EXISTS ux_administrador_unico_activo
    ON administrador (activo) WHERE activo = 1;

-- ---------------------------------------------------------------------
--  USUARIO: personas de la organización. El correo identifica al
--  usuario (no hay inicio de sesión), por eso es único.
-- ---------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS usuario (
    id                     INTEGER PRIMARY KEY AUTOINCREMENT,
    nombre_comun           TEXT    NOT NULL,
    correo                 TEXT    NOT NULL UNIQUE,
    organizacion           TEXT    NOT NULL,
    unidad_organizacional  TEXT    NOT NULL,
    localidad              TEXT    NOT NULL,
    estado                 TEXT    NOT NULL,
    pais                   TEXT    NOT NULL CHECK (length(pais) = 2),
    creado_en              TEXT    NOT NULL DEFAULT (datetime('now', 'localtime')),
    actualizado_en         TEXT    NOT NULL DEFAULT (datetime('now', 'localtime'))
);

-- ---------------------------------------------------------------------
--  EMISION_CERTIFICADO: relaciona a un usuario con cada certificado que
--  el administrador le ha emitido. Al regenerar, la emisión anterior
--  queda con vigente = 0. Solo una emisión vigente por usuario.
-- ---------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS emision_certificado (
    id                INTEGER PRIMARY KEY AUTOINCREMENT,
    usuario_id        INTEGER NOT NULL,
    certificado_id    INTEGER NOT NULL UNIQUE,
    administrador_id  INTEGER NOT NULL,
    vigente           INTEGER NOT NULL DEFAULT 1 CHECK (vigente IN (0, 1)),
    emitido_en        TEXT    NOT NULL DEFAULT (datetime('now', 'localtime')),
    reemplazado_en    TEXT,
    FOREIGN KEY (usuario_id)       REFERENCES usuario (id)       ON DELETE CASCADE,
    FOREIGN KEY (certificado_id)   REFERENCES certificado (id)   ON DELETE RESTRICT,
    FOREIGN KEY (administrador_id) REFERENCES administrador (id) ON DELETE RESTRICT
);

CREATE UNIQUE INDEX IF NOT EXISTS ux_emision_una_vigente_por_usuario
    ON emision_certificado (usuario_id) WHERE vigente = 1;

-- ---------------------------------------------------------------------
--  SOLICITUD_EMPLEO: datos de la solicitud, la cadena original que se
--  firmó, la firma (hexadecimal) y el certificado que la acompaña.
--  usuario_id es opcional: un certificado cargado puede no pertenecer
--  a ningún usuario registrado (por ejemplo, uno falso).
-- ---------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS solicitud_empleo (
    id                 INTEGER PRIMARY KEY AUTOINCREMENT,
    certificado_id     INTEGER NOT NULL,
    usuario_id         INTEGER,
    nombre_completo    TEXT    NOT NULL,
    correo             TEXT    NOT NULL,
    telefono           TEXT    NOT NULL,
    puesto             TEXT    NOT NULL,
    escolaridad        TEXT    NOT NULL,
    anios_experiencia  INTEGER NOT NULL CHECK (anios_experiencia BETWEEN 0 AND 60),
    motivacion         TEXT    NOT NULL,
    fecha_envio        TEXT    NOT NULL,
    cadena_original    TEXT    NOT NULL,
    firma_hex          TEXT    NOT NULL,
    algoritmo_firma    TEXT    NOT NULL DEFAULT 'RSA-SHA512',
    recibida_en        TEXT    NOT NULL DEFAULT (datetime('now', 'localtime')),
    FOREIGN KEY (certificado_id) REFERENCES certificado (id) ON DELETE RESTRICT,
    FOREIGN KEY (usuario_id)     REFERENCES usuario (id)     ON DELETE SET NULL
);

CREATE INDEX IF NOT EXISTS ix_solicitud_certificado ON solicitud_empleo (certificado_id);
CREATE INDEX IF NOT EXISTS ix_solicitud_usuario     ON solicitud_empleo (usuario_id);
CREATE INDEX IF NOT EXISTS ix_emision_administrador ON emision_certificado (administrador_id);
