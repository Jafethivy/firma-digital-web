/* ==================================================================
   FirmaTec · lógica de la interfaz
   Organizada en clases: un cliente de la API, utilidades de interfaz
   (avisos, modal, descargas) y un panel por cada sección.
   ================================================================== */
'use strict';

/* ------------------------------------------------------------------ utilidades */
const $ = (selector, raiz = document) => raiz.querySelector(selector);
const $$ = (selector, raiz = document) => [...raiz.querySelectorAll(selector)];

function escapar(texto) {
  return String(texto ?? '').replace(/[&<>"']/g, (c) =>
    ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));
}

function formatearFecha(iso) {
  if (!iso) return '';
  const fecha = new Date(iso.replace(' UTC', 'Z').replace(' ', 'T'));
  if (Number.isNaN(fecha.getTime())) return iso;
  return fecha.toLocaleString('es-MX', { dateStyle: 'medium', timeStyle: 'short' });
}

/** Extrae el CN (nombre) de un DN como "emailAddress=..,CN=Ana,OU=..". */
function nombreDeDN(dn) {
  const coincidencia = /(?:^|,)CN=([^,]+)/.exec(dn || '');
  return coincidencia ? coincidencia[1] : dn;
}

const ICONO_OK = '<svg viewBox="0 0 24 24" aria-label="aprobada"><path d="m5 12 5 5 9-10"/></svg>';
const ICONO_MAL = '<svg viewBox="0 0 24 24" aria-label="no aprobada"><path d="M6 6l12 12M18 6 6 18"/></svg>';

/* ------------------------------------------------------------------ API */
class ErrorAPI extends Error {
  constructor(estado, codigo, mensaje) {
    super(mensaje);
    this.estado = estado;
    this.codigo = codigo;
  }
}

class ClienteAPI {
  async #procesar(respuesta) {
    let cuerpo;
    try {
      cuerpo = await respuesta.json();
    } catch {
      throw new ErrorAPI(respuesta.status, 'RESPUESTA_INVALIDA',
        'El servidor respondió algo inesperado. Revisa que el programa siga en ejecución.');
    }
    if (!cuerpo.ok) throw new ErrorAPI(respuesta.status, cuerpo.codigo, cuerpo.mensaje);
    return cuerpo;
  }

  async #pedir(url, opciones) {
    let respuesta;
    try {
      respuesta = await fetch(url, opciones);
    } catch {
      throw new ErrorAPI(0, 'SIN_CONEXION',
        'No hay conexión con el servidor. Verifica que el programa «firma_digital» esté en ejecución.');
    }
    return this.#procesar(respuesta);
  }

  obtener(url) { return this.#pedir(url, { cache: 'no-store' }); }
  enviar(url, datos) { return this.#pedir(url, { method: 'POST', body: datos, cache: 'no-store' }); }
}

/* ------------------------------------------------------------------ avisos flotantes */
class Avisos {
  constructor(contenedor) { this.contenedor = contenedor; }

  mostrar(texto, tipo = 'info', duracion = 4500) {
    const aviso = document.createElement('div');
    aviso.className = `aviso ${tipo}`;
    aviso.textContent = texto;
    this.contenedor.append(aviso);
    setTimeout(() => aviso.remove(), duracion);
  }
}

/* ------------------------------------------------------------------ modal de confirmación */
class Modal {
  constructor() {
    this.fondo = $('#modal');
    this.casilla = $('#modal-casilla');
    this.aceptar = $('#modal-aceptar');
    this.casilla.addEventListener('change', () => { this.aceptar.disabled = !this.casilla.checked; });
  }

  /** Muestra la advertencia; obliga a marcar la casilla antes de aceptar. Devuelve una promesa booleana. */
  confirmar({ titulo, html, casilla, boton }) {
    $('#modal-titulo').textContent = titulo;
    $('#modal-texto').innerHTML = html;
    $('#modal-casilla-texto').textContent = casilla;
    this.aceptar.textContent = boton;
    this.casilla.checked = false;
    this.aceptar.disabled = true;
    this.fondo.hidden = false;
    this.casilla.focus();

    return new Promise((resolver) => {
      const cerrar = (valor) => {
        this.fondo.hidden = true;
        this.aceptar.onclick = null;
        $('#modal-cancelar').onclick = null;
        document.removeEventListener('keydown', alTeclear);
        resolver(valor);
      };
      const alTeclear = (e) => { if (e.key === 'Escape') cerrar(false); };
      this.aceptar.onclick = () => cerrar(true);
      $('#modal-cancelar').onclick = () => cerrar(false);
      document.addEventListener('keydown', alTeclear);
    });
  }
}

/* ------------------------------------------------------------------ descargas */
class Descargador {
  /** Descarga cada archivo con una pequeña pausa (los navegadores bloquean descargas simultáneas). */
  async descargarTodos(archivos) {
    for (const archivo of archivos) {
      this.descargar(archivo);
      await new Promise((r) => setTimeout(r, 350));
    }
  }

  descargar({ nombre, contenido }) {
    const url = URL.createObjectURL(new Blob([contenido], { type: 'application/x-pem-file' }));
    const enlace = Object.assign(document.createElement('a'), { href: url, download: nombre });
    document.body.append(enlace);
    enlace.click();
    enlace.remove();
    setTimeout(() => URL.revokeObjectURL(url), 2000);
  }
}

/* ------------------------------------------------------------------ estado global */
class EstadoSistema {
  constructor(api) {
    this.api = api;
    this.datos = { administrador: null, usuariosConCertificado: 0, totalSolicitudes: 0 };
    this.oyentes = [];
  }

  get hayAdministrador() { return this.datos.administrador !== null; }
  alCambiar(funcion) { this.oyentes.push(funcion); }

  async actualizar() {
    try {
      this.datos = await this.api.obtener('/api/estado');
    } catch (error) {
      app.avisos.mostrar(error.message, 'error', 8000);
    }
    this.oyentes.forEach((f) => f(this.datos));
  }
}

/* ------------------------------------------------------------------ panel base */
class Panel {
  constructor(id) {
    this.id = id;
    this.elemento = $(`#panel-${id}`);
  }

  mostrar() {
    this.elemento.hidden = false;
    this.alActivar();
  }

  ocultar() {
    this.elemento.hidden = true;
    this.alSalir();
  }

  alActivar() {}
  alSalir() {}

  /** Pone el botón en estado "trabajando" y devuelve una función para restaurarlo. */
  ocupar(boton, texto) {
    const original = boton.innerHTML;
    boton.disabled = true;
    boton.classList.add('cargando');
    boton.textContent = texto;
    return () => { boton.disabled = false; boton.classList.remove('cargando'); boton.innerHTML = original; };
  }

  alerta(tipo, titulo, texto, extra = '') {
    const icono = { error: '✕', advertencia: '!', exito: '✓', info: 'i' }[tipo];
    return `<div class="alerta alerta-${tipo}" role="${tipo === 'error' ? 'alert' : 'status'}">
      <div class="alerta-icono">${icono}</div>
      <div><h3>${escapar(titulo)}</h3><p>${texto}</p>${extra}</div></div>`;
  }

  /** Revisa campos obligatorios y archivos; marca en rojo lo que falte. */
  validarFormulario(formulario, archivosRequeridos = []) {
    $$('.error-campo', formulario).forEach((e) => e.remove());
    $$('.con-error', formulario).forEach((e) => e.classList.remove('con-error'));
    let primero = null;

    for (const control of $$('[required]', formulario)) {
      const valor = control.value.trim();
      let mensaje = '';
      if (!valor) mensaje = 'Este dato es obligatorio.';
      else if (control.type === 'email' && !/^[^@\s]+@[^@\s]+\.[^@\s]+$/.test(valor)) mensaje = 'Escribe un correo válido, por ejemplo nombre@tuxtla.tecnm.mx';
      else if (control.name === 'pais' && !/^[A-Za-z]{2}$/.test(valor)) mensaje = 'Usa el código de dos letras (MX).';
      else if (valor.includes('|')) mensaje = 'El carácter «|» no está permitido.';
      if (mensaje) {
        const campo = control.closest('.campo');
        campo.classList.add('con-error');
        campo.insertAdjacentHTML('beforeend', `<small class="error-campo">${mensaje}</small>`);
        primero ??= control;
      }
    }
    for (const nombre of archivosRequeridos) {
      const zona = $(`.zona-archivo[data-archivo="${nombre}"]`, formulario);
      if (!zona.querySelector('input').files.length) {
        zona.classList.add('con-error');
        zona.insertAdjacentHTML('beforeend', '<small class="error-campo">Falta cargar este archivo.</small>');
        primero ??= zona.querySelector('label');
      }
    }
    if (primero) {
      primero.scrollIntoView({ behavior: 'smooth', block: 'center' });
      primero.focus?.();
      app.avisos.mostrar('Revisa los campos marcados en rojo.', 'error');
    }
    return !primero;
  }

  tablaCertificado(c) {
    return `<dl class="datos-certificado">
      <dt>Titular</dt><dd>${escapar(c.titular.nombre)} &lt;${escapar(c.titular.correo)}&gt;</dd>
      <dt>Emisor</dt><dd>${escapar(nombreDeDN(c.emisor))}${c.autofirmado ? ' <span class="insignia aviso">autofirmado</span>' : ''}</dd>
      <dt>Número de serie</dt><dd class="mono">${escapar(c.numeroSerie)}</dd>
      <dt>Vigencia</dt><dd>${formatearFecha(c.validoDesde)} → ${formatearFecha(c.validoHasta)}</dd>
      <dt>Huella SHA-256</dt><dd class="mono">${escapar(c.huellaSha256)}</dd>
    </dl>`;
  }
}

/* ------------------------------------------------------------------ zonas de archivo (arrastrar y soltar) */
class ZonaArchivo {
  constructor(zona) {
    this.zona = zona;
    this.input = $('input', zona);
    this.textoOriginal = $('small', zona).textContent;
    this.input.addEventListener('change', () => this.actualizar());
    ['dragenter', 'dragover'].forEach((ev) => zona.addEventListener(ev, (e) => {
      e.preventDefault(); zona.classList.add('arrastrando');
    }));
    ['dragleave', 'drop'].forEach((ev) => zona.addEventListener(ev, () => zona.classList.remove('arrastrando')));
    zona.addEventListener('drop', (e) => {
      e.preventDefault();
      if (e.dataTransfer.files.length) {
        this.input.files = e.dataTransfer.files;
        this.actualizar();
      }
    });
  }

  actualizar() {
    const archivo = this.input.files[0];
    this.zona.classList.remove('con-error');
    $('.error-campo', this.zona)?.remove();
    this.zona.classList.toggle('cargado', Boolean(archivo));
    $('small', this.zona).textContent = archivo ? `✓ ${archivo.name} cargado · clic para cambiarlo` : this.textoOriginal;
  }

  limpiar() {
    this.input.value = '';
    this.actualizar();
  }
}

/* ------------------------------------------------------------------ paneles que generan llaves + certificado */
class PanelGeneracion extends Panel {
  constructor(id, { url, boton, textoOcupado }) {
    super(id);
    this.url = url;
    this.formulario = $(`#form-${id}`);
    this.boton = $(boton);
    this.textoOcupado = textoOcupado;
    this.resultado = $(`#resultado-${id}`);
    this.formulario.addEventListener('submit', (e) => { e.preventDefault(); this.generar(); });
  }

  /** Cada hijo describe la advertencia de regeneración. */
  advertenciaRegeneracion() { throw new Error('Debe implementarse en la clase hija'); }
  archivosRequeridos() { return []; }
  siguientePaso() { return ''; }

  async generar(confirmado = false) {
    if (!this.validarFormulario(this.formulario, this.archivosRequeridos())) return;
    const datos = new FormData(this.formulario);
    if (confirmado) datos.set('confirmar', '1');

    const restaurar = this.ocupar(this.boton, this.textoOcupado);
    this.resultado.innerHTML = '';
    try {
      const respuesta = await app.api.enviar(this.url, datos);
      await this.mostrarResultado(respuesta);
      app.estado.actualizar();
    } catch (error) {
      restaurar();
      if (error.codigo === 'REQUIERE_CONFIRMACION' && !confirmado) {
        const aceptado = await app.modal.confirmar(this.advertenciaRegeneracion(error.message));
        if (aceptado) return this.generar(true);
        app.avisos.mostrar('No se regeneró nada: tus llaves y certificado actuales siguen igual.');
        return;
      }
      this.mostrarError(error);
      return;
    }
    restaurar();
  }

  mostrarError(error) {
    this.resultado.innerHTML = this.alerta('error', 'No se pudo generar el certificado', escapar(error.message));
    this.resultado.scrollIntoView({ behavior: 'smooth', block: 'start' });
  }

  async mostrarResultado(respuesta) {
    this.archivos = respuesta.archivos;
    const lista = respuesta.archivos.map((a, i) => `
      <li class="archivo ${a.secreto ? 'secreto' : ''}">
        <div class="archivo-icono">${a.nombre.endsWith('.crt') ? 'CRT' : 'PEM'}</div>
        <div class="archivo-datos"><div class="archivo-nombre">${escapar(a.nombre)}</div>
          <div class="archivo-desc">${escapar(a.descripcion)}</div></div>
        <button class="boton boton-secundario boton-pequeno" type="button" data-descargar="${i}">Descargar de nuevo</button>
      </li>`).join('');

    this.resultado.innerHTML = `
      <section class="tarjeta" aria-live="polite">
        <div class="resultado-encabezado">
          <div class="insignia-grande">✓</div>
          <div><h2>${respuesta.regenerado ? 'Llaves y certificado regenerados' : 'Llaves y certificado generados'}</h2>
          <p>Los tres archivos se están descargando a tu equipo. Si el navegador pregunta, permite las descargas múltiples.</p></div>
        </div>
        <ul class="archivos">${lista}</ul>
        ${this.alerta('advertencia', 'Guarda tu llave privada ahora',
          'El sistema no conserva ninguna copia. Si la pierdes tendrás que regenerar tus llaves. ' +
          'Estos botones de «Descargar de nuevo» desaparecen al salir de esta sección.')}
        <h3 class="tarjeta-titulo">Certificado emitido</h3>
        ${this.tablaCertificado(respuesta.certificado)}
        ${this.siguientePaso()}
      </section>`;

    $$('[data-descargar]', this.resultado).forEach((b) =>
      b.addEventListener('click', () => app.descargador.descargar(this.archivos[b.dataset.descargar])));
    this.resultado.scrollIntoView({ behavior: 'smooth', block: 'start' });
    app.avisos.mostrar('Descargando 3 archivos…', 'exito');
    await app.descargador.descargarTodos(respuesta.archivos);
  }

  /** Al salir de la sección se olvidan los archivos (incluida la llave privada) que quedaban en memoria. */
  alSalir() {
    this.archivos = null;
    this.resultado.innerHTML = '';
  }
}

class PanelAdministrador extends PanelGeneracion {
  constructor() {
    super('admin', { url: '/api/admin/generar', boton: '#boton-admin', textoOcupado: 'Generando llave RSA de 2048 bits…' });
    this.actual = $('#admin-actual');
    app.estado.alCambiar((datos) => this.pintarActual(datos));
  }

  pintarActual({ administrador, usuariosConCertificado }) {
    if (!administrador) {
      this.actual.innerHTML = this.alerta('info', 'Aún no hay administrador',
        'Este es el primer paso: mientras no exista el certificado del administrador, ningún usuario puede obtener el suyo.');
      $('#titulo-form-admin').textContent = 'Datos del administrador';
      this.boton.textContent = 'Generar llaves y certificado';
      return;
    }
    const d = administrador.datos;
    this.actual.innerHTML = `
      <section class="tarjeta">
        <h2 class="tarjeta-titulo">Administrador actual <span class="insignia ok">Activo</span></h2>
        ${this.tablaCertificado(administrador.certificado)}
        ${this.alerta('advertencia', 'Regenerar afecta a toda la organización',
          `Hay <strong>${usuariosConCertificado}</strong> certificado(s) de usuario emitido(s) con la llave actual.
           Si regeneras, ninguno de ellos (ni las solicitudes firmadas con ellos) pasará la verificación de la cadena de confianza.`)}
      </section>`;
    $('#titulo-form-admin').textContent = 'Regenerar llaves del administrador';
    this.boton.textContent = 'Regenerar llaves y certificado';
    // Prellenar con los datos actuales para facilitar la regeneración.
    for (const [campo, valor] of Object.entries({ nombre: d.nombre, correo: d.correo, unidad: d.unidad,
      organizacion: d.organizacion, localidad: d.localidad, estado: d.estado, pais: d.pais })) {
      const control = this.formulario.elements[campo];
      if (control && !control.dataset.editado) control.value = valor;
    }
  }

  alActivar() {
    $$('input', this.formulario).forEach((c) => c.addEventListener('input', () => { c.dataset.editado = '1'; }, { once: true }));
  }

  advertenciaRegeneracion() {
    const n = app.estado.datos.usuariosConCertificado;
    return {
      titulo: '¿Regenerar la llave del administrador?',
      html: `<p>Toda la cadena de confianza depende de la llave actual del administrador. Si la regeneras:</p>
        <ul><li>Los <strong>${n}</strong> certificado(s) de usuario emitidos hasta ahora dejarán de verificarse como emitidos por el administrador.</li>
        <li>Las solicitudes ya recibidas aparecerán como <strong>no confiables</strong> en la revisión.</li>
        <li>Cada usuario tendrá que regenerar su certificado con la nueva llave.</li></ul>`,
      casilla: 'Entiendo que se invalidan TODOS los certificados de usuario emitidos, no solo el mío.',
      boton: 'Sí, regenerar',
    };
  }

  siguientePaso() {
    return this.alerta('info', 'Siguiente paso',
      'Con tu llave privada ya puedes autorizar los certificados de los usuarios en el Panel de usuario.',
      '<div class="acciones"><a class="boton boton-primario boton-pequeno" href="#usuario">Ir al Panel de usuario →</a></div>');
  }
}

class PanelUsuario extends PanelGeneracion {
  constructor() {
    super('usuario', { url: '/api/usuarios/generar', boton: '#boton-usuario', textoOcupado: 'Generando y firmando certificado…' });
    this.avisoSinAdmin = $('#aviso-sin-admin-usuario');
    this.avisoExistente = $('#aviso-usuario-existente');
    this.zonaLlave = new ZonaArchivo($('.zona-archivo', this.formulario));
    this.formulario.elements.correo.addEventListener('change', () => this.consultarCorreo());
    app.estado.alCambiar(() => this.pintarAvisoAdmin());
  }

  archivosRequeridos() { return app.estado.hayAdministrador ? ['llave_admin'] : []; }

  pintarAvisoAdmin() {
    this.avisoSinAdmin.innerHTML = app.estado.hayAdministrador ? '' : this.alerta('error',
      'Todavía no se puede emitir tu certificado',
      'Aún no existe el certificado del administrador, que es quien debe firmar el tuyo. Pide al administrador que lo genere primero.',
      '<div class="acciones"><a class="boton boton-secundario boton-pequeno" href="#admin">Ir al Panel de administrador</a></div>');
  }

  async consultarCorreo() {
    const correo = this.formulario.elements.correo.value.trim();
    this.avisoExistente.innerHTML = '';
    if (!correo) return;
    try {
      const r = await app.api.obtener(`/api/usuarios/consultar?correo=${encodeURIComponent(correo)}`);
      if (r.tieneCertificado) {
        this.avisoExistente.innerHTML = this.alerta('advertencia', `${r.nombre} ya tiene un certificado vigente`,
          'Si continúas, se generará un par de llaves nuevo y el certificado anterior quedará reemplazado. Te pediremos confirmación.');
      }
    } catch { /* la consulta es solo informativa */ }
  }

  alActivar() { this.pintarAvisoAdmin(); }
  alSalir() { super.alSalir(); this.zonaLlave.limpiar(); }

  advertenciaRegeneracion() {
    return {
      titulo: '¿Regenerar tus llaves?',
      html: `<p>Ya existe un certificado para este correo. Si lo regeneras:</p>
        <ul><li>Se creará un par de llaves nuevo y tu certificado anterior quedará reemplazado.</li>
        <li>Las firmas que hiciste con tu llave anterior <strong>ya no podrán verificarse con la nueva</strong>.</li></ul>`,
      casilla: 'Entiendo que mis firmas anteriores no se podrán verificar con mi nuevo par de llaves.',
      boton: 'Sí, regenerar mis llaves',
    };
  }

  siguientePaso() {
    return this.alerta('info', 'Siguiente paso',
      'Usa tu llave privada y tu certificado para firmar tu solicitud de empleo.',
      '<div class="acciones"><a class="boton boton-primario boton-pequeno" href="#solicitud">Llenar solicitud de empleo →</a></div>');
  }
}

/* ------------------------------------------------------------------ solicitud de empleo */
class PanelSolicitud extends Panel {
  constructor() {
    super('solicitud');
    this.formulario = $('#form-solicitud');
    this.boton = $('#boton-solicitud');
    this.resultado = $('#resultado-solicitud');
    this.zonas = $$('.zona-archivo', this.formulario).map((z) => new ZonaArchivo(z));
    this.formulario.addEventListener('submit', (e) => { e.preventDefault(); this.enviar(); });
  }

  async enviar() {
    if (!this.validarFormulario(this.formulario, ['llave_privada', 'certificado'])) return;
    const restaurar = this.ocupar(this.boton, 'Firmando con SHA-512…');
    this.resultado.innerHTML = '';
    try {
      const { solicitud } = await app.api.enviar('/api/solicitudes', new FormData(this.formulario));
      this.mostrarRecibo(solicitud);
      this.formulario.reset();
      this.zonas.forEach((z) => z.limpiar());
      app.estado.actualizar();
      app.avisos.mostrar(`Solicitud #${solicitud.id} firmada y enviada.`, 'exito');
    } catch (error) {
      this.resultado.innerHTML = this.alerta('error', 'No se pudo enviar la solicitud', escapar(error.message));
    } finally {
      restaurar();
      this.resultado.scrollIntoView({ behavior: 'smooth', block: 'start' });
    }
  }

  mostrarRecibo(s) {
    const confiable = s.verificacionCadena.valido;
    this.resultado.innerHTML = `
      <section class="tarjeta">
        <div class="resultado-encabezado">
          <div class="insignia-grande">✓</div>
          <div><h2>Solicitud #${s.id} firmada y enviada</h2>
          <p>Tu llave privada se usó solo para firmar y ya se descartó.</p></div>
        </div>
        ${confiable ? '' : this.alerta('advertencia', 'Tu certificado no aparece como emitido por el administrador actual',
          'La solicitud se guardó, pero en la revisión se mostrará como no confiable. Si el administrador regeneró su llave, genera un certificado nuevo.')}
        <div class="bloque-tecnico"><h4>Cadena original firmada</h4><pre class="caja-mono">${escapar(s.cadenaOriginal)}</pre></div>
        <div class="bloque-tecnico" style="margin-top:16px"><h4>Firma (RSA + SHA-512, hexadecimal)</h4><pre class="caja-mono">${escapar(s.firmaHex)}</pre></div>
      </section>`;
  }

  alSalir() { this.zonas.forEach((z) => z.limpiar()); }
}

/* ------------------------------------------------------------------ revisión de solicitudes */
class PanelRevision extends Panel {
  constructor() {
    super('revision');
    this.lista = $('#lista-solicitudes');
    this.resumen = $('#resumen-revision');
    this.filtro = 'todas';
    this.solicitudes = [];
    this.detalles = new Map();
    $('#boton-actualizar').addEventListener('click', () => this.cargar(true));
    $$('.filtro').forEach((b) => b.addEventListener('click', () => {
      $$('.filtro').forEach((x) => x.classList.toggle('activo', x === b));
      this.filtro = b.dataset.filtro;
      this.pintarLista();
    }));
  }

  alActivar() { this.cargar(); }

  async cargar(avisar = false) {
    this.lista.innerHTML = '<div class="vacio">Verificando firmas y certificados…</div>';
    try {
      const { solicitudes } = await app.api.obtener('/api/solicitudes');
      this.solicitudes = solicitudes;
      this.detalles.clear();
      this.pintarResumen();
      this.pintarLista();
      if (avisar) app.avisos.mostrar('Verificaciones recalculadas.', 'exito');
    } catch (error) {
      this.lista.innerHTML = this.alerta('error', 'No se pudieron cargar las solicitudes', escapar(error.message));
    }
  }

  esCorrecta(s) { return s.verificacionFirma.valido && s.verificacionCadena.valido; }

  pintarResumen() {
    const total = this.solicitudes.length;
    const firmas = this.solicitudes.filter((s) => s.verificacionFirma.valido).length;
    const cadenas = this.solicitudes.filter((s) => s.verificacionCadena.valido).length;
    const problemas = this.solicitudes.filter((s) => !this.esCorrecta(s)).length;
    this.resumen.innerHTML = `
      <div class="metrica"><div class="metrica-valor">${total}</div><div class="metrica-etiqueta">Solicitudes recibidas</div></div>
      <div class="metrica buena"><div class="metrica-valor">${firmas}</div><div class="metrica-etiqueta">Con firma válida</div></div>
      <div class="metrica buena"><div class="metrica-valor">${cadenas}</div><div class="metrica-etiqueta">Emitidas por el administrador</div></div>
      <div class="metrica ${problemas ? 'mala' : ''}"><div class="metrica-valor">${problemas}</div><div class="metrica-etiqueta">Con algún problema</div></div>`;
  }

  insignia(resultado) {
    return `<span class="insignia ${resultado.valido ? 'ok' : 'mal'}">${resultado.valido ? '✓' : '✕'} ${escapar(resultado.resumen)}</span>`;
  }

  pintarLista() {
    const visibles = this.solicitudes.filter((s) => this.filtro === 'todas'
      || (this.filtro === 'correctas' ? this.esCorrecta(s) : !this.esCorrecta(s)));
    if (!this.solicitudes.length) {
      this.lista.innerHTML = `<div class="vacio"><strong>Aún no hay solicitudes</strong>
        Cuando un usuario firme y envíe su solicitud de empleo aparecerá aquí.<br><br>
        <a class="boton boton-secundario boton-pequeno" href="#solicitud">Ir a Solicitud de empleo</a></div>`;
      return;
    }
    if (!visibles.length) {
      this.lista.innerHTML = '<div class="vacio">Ninguna solicitud coincide con este filtro.</div>';
      return;
    }
    this.lista.innerHTML = visibles.map((s) => `
      <article class="solicitud ${this.esCorrecta(s) ? 'correcta' : 'con-problema'}" data-id="${s.id}">
        <div class="solicitud-fila" role="button" tabindex="0" aria-expanded="false">
          <div>
            <div class="solicitud-nombre">#${s.id} · ${escapar(s.nombre)}</div>
            <div class="solicitud-meta">${escapar(s.puesto)} · ${escapar(s.correo)} · ${formatearFecha(s.fechaEnvio)}</div>
          </div>
          <div class="solicitud-veredictos">
            <div class="veredicto">Firma${this.insignia(s.verificacionFirma)}</div>
            <div class="veredicto">Cadena de confianza${this.insignia(s.verificacionCadena)}</div>
            <svg class="flecha" viewBox="0 0 24 24" aria-hidden="true"><path d="m9 6 6 6-6 6"/></svg>
          </div>
        </div>
      </article>`).join('');

    $$('.solicitud-fila', this.lista).forEach((fila) => {
      const alternar = () => this.alternarDetalle(fila.closest('.solicitud'));
      fila.addEventListener('click', alternar);
      fila.addEventListener('keydown', (e) => { if (e.key === 'Enter' || e.key === ' ') { e.preventDefault(); alternar(); } });
    });
  }

  async alternarDetalle(tarjeta) {
    const abierta = tarjeta.classList.toggle('abierta');
    $('.solicitud-fila', tarjeta).setAttribute('aria-expanded', abierta);
    $('.solicitud-detalle', tarjeta)?.remove();
    if (!abierta) return;

    const id = Number(tarjeta.dataset.id);
    tarjeta.insertAdjacentHTML('beforeend', '<div class="solicitud-detalle">Cargando detalle…</div>');
    try {
      if (!this.detalles.has(id)) {
        this.detalles.set(id, (await app.api.obtener(`/api/solicitudes/${id}`)).solicitud);
      }
      $('.solicitud-detalle', tarjeta).outerHTML = this.detalleHTML(this.detalles.get(id));
    } catch (error) {
      $('.solicitud-detalle', tarjeta).innerHTML = this.alerta('error', 'No se pudo cargar el detalle', escapar(error.message));
    }
  }

  comprobacionesHTML(resultado) {
    return `<ul class="comprobaciones">${resultado.comprobaciones.map((c) => `
      <li class="comprobacion ${c.aprobada ? 'ok' : 'mal'}"><span class="comprobacion-marca">${c.aprobada ? ICONO_OK : ICONO_MAL}</span>
        <div><strong>${escapar(c.nombre)}</strong><span>${escapar(c.explicacion)}</span></div></li>`).join('')}</ul>`;
  }

  detalleHTML(s) {
    let notas = '';
    if (!s.usuarioRegistrado) {
      notas += this.alerta('advertencia', 'Certificado desconocido',
        'Este certificado no corresponde a ningún usuario al que el sistema le haya emitido un certificado.');
    } else if (!s.certificadoVigenteDelUsuario) {
      notas += this.alerta('info', 'El usuario ya regeneró su certificado',
        'Esta solicitud se firmó con un certificado anterior del usuario. La verificación usa el certificado que acompañó a la solicitud.');
    }
    if (s.cadenaOriginalAlFirmar && s.cadenaOriginalAlFirmar !== s.cadenaOriginal) {
      notas += this.alerta('error', 'Los datos guardados cambiaron después de firmar',
        'La cadena original reconstruida con los datos actuales no es igual a la que se firmó.');
    }
    return `<div class="solicitud-detalle">
      ${notas}
      <div class="verificaciones">
        <div class="verificacion">
          <h4>Verificación 1 · Firma</h4>
          <p class="pregunta">¿La firma es válida contra el certificado que acompaña a la solicitud?</p>
          ${this.comprobacionesHTML(s.verificacionFirma)}
        </div>
        <div class="verificacion">
          <h4>Verificación 2 · Cadena de confianza</h4>
          <p class="pregunta">¿Ese certificado fue emitido por el administrador?</p>
          ${this.comprobacionesHTML(s.verificacionCadena)}
        </div>
      </div>
      <div class="datos-solicitud">
        <div><span>Teléfono</span>${escapar(s.telefono)}</div>
        <div><span>Escolaridad</span>${escapar(s.escolaridad)}</div>
        <div><span>Años de experiencia</span>${s.aniosExperiencia}</div>
      </div>
      <div class="bloque-tecnico"><h4>Motivo</h4><p style="margin:0;white-space:pre-wrap">${escapar(s.motivacion)}</p></div>
      <div class="bloque-tecnico"><h4>Certificado que acompaña a la solicitud</h4>${this.tablaCertificado(s.certificado)}</div>
      <div class="bloque-tecnico"><h4>Cadena original (reconstruida con los datos guardados)</h4><pre class="caja-mono">${escapar(s.cadenaOriginal)}</pre></div>
      <div class="bloque-tecnico"><h4>Firma (hexadecimal)</h4><pre class="caja-mono">${escapar(s.firmaHex)}</pre></div>
    </div>`;
  }
}

/* ------------------------------------------------------------------ inicio */
class PanelInicio extends Panel {
  constructor() {
    super('inicio');
    app.estado.alCambiar((datos) => this.pintar(datos));
  }

  pintar({ administrador, usuariosConCertificado, totalSolicitudes }) {
    const hechos = [Boolean(administrador), usuariosConCertificado > 0, totalSolicitudes > 0, false];
    $$('.flujo-paso').forEach((paso, i) => paso.classList.toggle('hecho', hechos[i]));
  }
}

/* ------------------------------------------------------------------ aplicación */
class Aplicacion {
  constructor() {
    this.api = new ClienteAPI();
    this.avisos = new Avisos($('#avisos'));
    this.modal = new Modal();
    this.descargador = new Descargador();
    this.estado = new EstadoSistema(this.api);
    this.panelActual = null;
  }

  iniciar() {
    this.paneles = Object.fromEntries([
      new PanelInicio(), new PanelAdministrador(), new PanelUsuario(), new PanelSolicitud(), new PanelRevision(),
    ].map((p) => [p.id, p]));

    this.estado.alCambiar((datos) => this.pintarLateral(datos));
    window.addEventListener('hashchange', () => this.navegar());
    this.estado.actualizar();
    this.navegar();
  }

  navegar() {
    const id = location.hash.slice(1) || 'inicio';
    const panel = this.paneles[id] ?? this.paneles.inicio;
    if (panel === this.panelActual) return;
    this.panelActual?.ocultar();
    this.panelActual = panel;
    panel.mostrar();
    $$('.menu-item').forEach((a) => a.classList.toggle('activo', a.dataset.panel === panel.id));
    window.scrollTo({ top: 0 });
  }

  pintarLateral({ administrador, totalSolicitudes }) {
    $('#chip-admin').innerHTML = administrador
      ? `<span class="punto" style="background:#5fd39b"></span>Administrador activo<strong>${escapar(administrador.datos.nombre)}</strong>`
      : '<span class="punto" style="background:#f0a020"></span>Sin administrador<strong>Genera el certificado raíz</strong>';
    $('#estado-paso-1').classList.toggle('listo', Boolean(administrador));
    $('#contador-solicitudes').textContent = totalSolicitudes || '';
  }
}

const app = new Aplicacion();
document.addEventListener('DOMContentLoaded', () => app.iniciar());
