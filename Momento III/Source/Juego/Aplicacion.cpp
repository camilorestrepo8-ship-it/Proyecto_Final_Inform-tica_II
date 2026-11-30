#include "Aplicacion.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include "../nucleo/Archivo.h"
#include <sstream>
#include "../gui/Animador.h"

namespace {
constexpr double W = Escena::ANCHO, H = Escena::ALTO;

std::string textoEspadaSoltada(int n) {
    if (n <= 0) return "Nunca soltaste la espada";
    return "Soltaste la espada " + std::to_string(n) + (n == 1 ? " vez" : " veces");
}

void textoSombra(Escena& e, double x, double y, const std::string& t, int tam, Color col, Alineacion al = Alineacion::IZQ, bool neg = false) {
    e.texto(x + 2, y + 2, t, tam, Color(0, 0, 0, 170), al, neg);
    e.texto(x, y, t, tam, col, al, neg);
}
bool dentro(double x, double y, double bx, double by, double bw, double bh) { return x >= bx && x <= bx + bw && y >= by && y <= by + bh; }
}  // namespace

Aplicacion::Aplicacion(std::string raizAssets, std::string archivoProgreso)
    : raiz_(std::move(raizAssets)), archivoProgreso_(std::move(archivoProgreso)) {}

bool Aplicacion::iniciar(std::string* error) {
    if (!rec_.cargar(raiz_, error)) return false;
    cargarProgreso();
    gestor_.iniciarPartidaNueva();
    irA(EstadoJuego::MENU);
    return true;
}

std::string Aplicacion::claveSprite() const {
    if (gestor_.getPersonajeElegido() == TipoPersonaje::BUTTERS) return "butters";
    return gestor_.getSkin() == SkinPersonaje::DICTADOR ? "cartman_dictador" : "cartman";
}

// ---------------------------------------------------------------- progreso en disco
void Aplicacion::cargarProgreso() {
    if (archivoProgreso_.empty()) return;
    std::ifstream f(rutaArchivo(archivoProgreso_));
    if (!f) return;
    std::stringstream ss; ss << f.rdbuf();
    gestor_.getProgreso() = ProgresoSecreto::deserializar(ss.str());
}
void Aplicacion::guardarProgreso() const {
    if (archivoProgreso_.empty()) return;
    std::ofstream f(rutaArchivo(archivoProgreso_));
    if (f) f << gestor_.getProgreso().serializar();
}

// ---------------------------------------------------------------- estados
void Aplicacion::irA(EstadoJuego e) {
    estado_ = e;
    foco_ = 0;
    controles_ = false;
    tPantalla_ = 0.0;
    if (e == EstadoJuego::SELECCION) foco_ = 0;
    mouseAbajo_ = false;
}

void Aplicacion::empezarNivel(int numero) {
    std::string err;
    std::unique_ptr<Nivel> nuevo;
    if (numero == 2) {
        auto n = std::make_unique<NivelHuida>();
        if (n->inicializar(rec_.rutaJsonNivel2(), gestor_.crearJugadorElegido(Vector2D(0, 0)), &err)) nuevo = std::move(n);
    } else {
        auto n = std::make_unique<NivelInfiltracion>();
        if (n->inicializar(rec_.rutaJsonNivel1(), gestor_.crearJugadorElegido(Vector2D(0, 0)), &gestor_.getMemoriaGuardias(), &err)) {
            n->setDificultad(gestor_.getDificultad());
            nuevo = std::move(n);
        }
    }
    if (!nuevo) {                                   // el nivel no cargó: se vuelve al menú y se muestra por qué
        nivel_.reset();
        errorCarga_ = err.empty() ? "No se pudo cargar el nivel." : err;
        irA(EstadoJuego::MENU);
        return;
    }
    errorCarga_.clear();
    nivel_ = std::move(nuevo);
    const bool conos = op_.mostrarConos, colis = op_.mostrarColisiones;
    op_ = OpcionesVista();
    op_.mostrarConos = conos; op_.mostrarColisiones = colis;
    op_.clavePersonaje = claveSprite();
    izq_ = der_ = arr_ = abj_ = correr_ = false;
    bufferSalto_ = 0.0; pedirInteractuar_ = pedirHabilidad_ = pedirLanzar_ = false; mouseAbajo_ = false;
    acumulador_ = 0.0; finPendiente_ = false; retardoFinal_ = 0.0; avisoDesbloqueo_ = false;
}

std::vector<Aplicacion::Boton> Aplicacion::botones() const {
    std::vector<Boton> b;
    if (controles_) { b.push_back({490, 648, 300, 50, "Volver", VOLVER}); return b; }
    switch (estado_) {
        case EstadoJuego::MENU:
            b.push_back({470, 380, 340, 58, "Jugar", JUGAR});
            b.push_back({470, 452, 340, 58, "Cómo se juega", COMO_SE_JUEGA});
            b.push_back({470, 524, 340, 58, "Salir", SALIR});
            break;
        case EstadoJuego::SELECCION:
            b.push_back({200, 150, 400, 440, "", CARTMAN});
            b.push_back({680, 150, 400, 440, "", BUTTERS});
            b.push_back({440, 622, 400, 56, std::string("Jugar con ") + (eleccion_ == 0 ? "Cartman" : "Butters"), EMPEZAR});
            b.push_back({30, 634, 170, 46, "Volver", VOLVER});
            b.push_back({880, 628, 370, 46, std::string("Dificultad: ") + PerfilDificultad::nombre(gestor_.getDificultad()), DIFICULTAD});
            break;
        case EstadoJuego::PAUSA:
            b.push_back({470, 270, 340, 54, "Continuar", CONTINUAR});
            b.push_back({470, 336, 340, 54, "Reiniciar el nivel", REINICIAR});
            b.push_back({470, 402, 340, 54, "Cómo se juega", COMO_SE_JUEGA});
            b.push_back({470, 468, 340, 54, "Menú principal", MENU});
            break;
        case EstadoJuego::VICTORIA:
            if (numeroNivel() == 1) b.push_back({310, 626, 300, 52, "Ir al Nivel 2", SIGUIENTE_NIVEL});
            else b.push_back({310, 626, 300, 52, "Jugar de nuevo", JUGAR_DE_NUEVO});
            b.push_back({670, 626, 300, 52, "Menú principal", MENU});
            break;
        case EstadoJuego::DERROTA:
            b.push_back({310, 626, 300, 52, "Reintentar", REINTENTAR});
            b.push_back({670, 626, 300, 52, "Menú principal", MENU});
            break;
        default: break;
    }
    return b;
}

void Aplicacion::sonar(Sonido s, double volumen) {
    if (sonidos_.size() >= 64) sonidos_.erase(sonidos_.begin());
    sonidos_.push_back(EventoSonido{s, volumen});
}

void Aplicacion::activar(int id) {
    if (id == CARTMAN || id == BUTTERS) { if ((id == CARTMAN) != (eleccion_ == 0)) sonar(Sonido::MENU_MOVER); }
    else if (id == DIFICULTAD) cambiarDificultad(+1, true);
    else sonar(Sonido::MENU_ACEPTAR);
    switch (id) {
        case JUGAR: irA(EstadoJuego::SELECCION); break;
        case COMO_SE_JUEGA: controles_ = true; origenControles_ = estado_; foco_ = 0; break;
        case SALIR: salir_ = true; break;
        case VOLVER:
            if (controles_) { controles_ = false; foco_ = 0; }
            else if (estado_ == EstadoJuego::SELECCION) irA(EstadoJuego::MENU);
            break;
        case CARTMAN: eleccion_ = 0; break;
        case BUTTERS: eleccion_ = 1; break;
        case EMPEZAR:
            gestor_.seleccionarPersonaje(eleccion_ == 0 ? TipoPersonaje::CARTMAN : TipoPersonaje::BUTTERS);
            gestor_.iniciarPartidaNueva();
            puntajeN1_ = 0; resultadoN1_ = ResultadoNivel{};
            empezarNivel(1);
            if (nivel_) irA(EstadoJuego::JUGANDO);
            break;
        case CONTINUAR: irA(EstadoJuego::JUGANDO); break;
        case SIGUIENTE_NIVEL:                              // Nivel 1 superado → Nivel 2 en la misma partida
            empezarNivel(2);
            irA(nivel_ ? EstadoJuego::JUGANDO : EstadoJuego::MENU);
            break;
        case REINICIAR: case REINTENTAR:
            if (numeroNivel() == 2) {                      // se repite la huida; el Nivel 1 de esta partida sigue valiendo
                empezarNivel(2);
            } else {
                gestor_.iniciarPartidaNueva();             // la memoria de los guardias NO se borra: recuerdan lo aprendido
                empezarNivel(1);
            }
            irA(nivel_ ? EstadoJuego::JUGANDO : EstadoJuego::MENU);
            break;
        case JUGAR_DE_NUEVO:
            gestor_.iniciarPartidaNueva();
            puntajeN1_ = 0; resultadoN1_ = ResultadoNivel{};
            empezarNivel(1);
            irA(nivel_ ? EstadoJuego::JUGANDO : EstadoJuego::MENU);
            break;
        case MENU: nivel_.reset(); irA(EstadoJuego::MENU); break;
        default: break;
    }
}

// ---------------------------------------------------------------- entrada
void Aplicacion::teclaSoltada(Tecla t) {
    switch (t) {
        case Tecla::IZQUIERDA: izq_ = false; break;
        case Tecla::DERECHA: der_ = false; break;
        case Tecla::ARRIBA: arr_ = false; break;
        case Tecla::ABAJO: abj_ = false; break;
        case Tecla::CORRER: correr_ = false; break;
        default: break;
    }
}

void Aplicacion::teclaPresionada(Tecla t) {
    if (t == Tecla::SILENCIO) {                                     // M: en cualquier pantalla
        silencio_ = !silencio_;
        avisoSonido_ = 1.8;
        return;
    }
    if (estado_ == EstadoJuego::JUGANDO) {
        switch (t) {
            case Tecla::IZQUIERDA: izq_ = true; break;
            case Tecla::DERECHA: der_ = true; break;
            case Tecla::ARRIBA: arr_ = true; break;
            case Tecla::ABAJO: abj_ = true; break;
            case Tecla::CORRER: correr_ = true; break;
            case Tecla::SALTO: bufferSalto_ = 0.12; break;
            case Tecla::INTERACTUAR: pedirInteractuar_ = true; break;
            case Tecla::HABILIDAD: pedirHabilidad_ = true; break;
            case Tecla::PAUSA: irA(EstadoJuego::PAUSA); sonar(Sonido::PAUSA); izq_ = der_ = arr_ = abj_ = correr_ = false; break;
            case Tecla::PISTA: op_.pistaRestante = 8.0; break;
            case Tecla::CONOS: op_.mostrarConos = !op_.mostrarConos; break;
            case Tecla::COLISIONES: op_.mostrarColisiones = !op_.mostrarColisiones; break;
            default: break;
        }
        return;
    }
    // ---- menús ----
    const auto bs = botones();
    auto mover = [&](int d) {
        if (bs.empty()) return;
        const int antes = foco_;
        do { foco_ = (foco_ + d + static_cast<int>(bs.size())) % static_cast<int>(bs.size()); } while (bs[foco_].texto.empty());
        if (foco_ != antes) sonar(Sonido::MENU_MOVER);
    };
    if (controles_) {
        if (t == Tecla::ACEPTAR || t == Tecla::PAUSA) { controles_ = false; foco_ = 0; sonar(Sonido::MENU_ACEPTAR); }
        return;
    }
    switch (estado_) {
        case EstadoJuego::SELECCION:
            if (t == Tecla::IZQUIERDA) { if (eleccion_ != 0) sonar(Sonido::MENU_MOVER); eleccion_ = 0; }
            else if (t == Tecla::DERECHA) { if (eleccion_ != 1) sonar(Sonido::MENU_MOVER); eleccion_ = 1; }
            else if (t == Tecla::ARRIBA) cambiarDificultad(+1, false);
            else if (t == Tecla::ABAJO) cambiarDificultad(-1, false);
            else if (t == Tecla::ACEPTAR) activar(EMPEZAR);
            else if (t == Tecla::PAUSA) activar(VOLVER);
            else if (t == Tecla::SKIN && eleccion_ == 0 && gestor_.getProgreso().puedeUsar(TipoPersonaje::CARTMAN, SkinPersonaje::DICTADOR)) {
                gestor_.elegirSkin(gestor_.getSkin() == SkinPersonaje::DICTADOR ? SkinPersonaje::NORMAL : SkinPersonaje::DICTADOR);
                sonar(Sonido::MENU_MOVER);
            }
            break;
        case EstadoJuego::PAUSA:
            if (t == Tecla::PAUSA) { irA(EstadoJuego::JUGANDO); sonar(Sonido::PAUSA); }
            else if (t == Tecla::ARRIBA) mover(-1);
            else if (t == Tecla::ABAJO) mover(1);
            else if (t == Tecla::ACEPTAR && foco_ < static_cast<int>(bs.size())) activar(bs[foco_].id);
            break;
        default:     // MENU, VICTORIA, DERROTA
            if (t == Tecla::ARRIBA || t == Tecla::IZQUIERDA) mover(-1);
            else if (t == Tecla::ABAJO || t == Tecla::DERECHA) mover(1);
            else if (t == Tecla::ACEPTAR && foco_ < static_cast<int>(bs.size())) activar(bs[foco_].id);
            break;
    }
}

void Aplicacion::mouseMovido(double x, double y) {
    mx_ = x; my_ = y;
    if (estado_ == EstadoJuego::JUGANDO) return;
    const auto bs = botones();
    for (std::size_t i = 0; i < bs.size(); ++i)
        if (dentro(x, y, bs[i].x, bs[i].y, bs[i].w, bs[i].h) && !bs[i].texto.empty() && foco_ != static_cast<int>(i)) {
            foco_ = static_cast<int>(i);
            sonar(Sonido::MENU_MOVER);
        }
}

void Aplicacion::mouseBoton(bool presionado, double x, double y) {
    mx_ = x; my_ = y;
    if (estado_ == EstadoJuego::JUGANDO) {
        if (presionado) mouseAbajo_ = true;
        else if (mouseAbajo_) { mouseAbajo_ = false; pedirLanzar_ = true; }
        return;
    }
    if (!presionado) return;
    for (const Boton& b : botones())
        if (dentro(x, y, b.x, b.y, b.w, b.h)) { activar(b.id); break; }
}

void Aplicacion::perdioFoco() {
    if (estado_ == EstadoJuego::JUGANDO) { irA(EstadoJuego::PAUSA); sonar(Sonido::PAUSA); izq_ = der_ = arr_ = abj_ = correr_ = false; }
}

// ---------------------------------------------------------------- bucle
EntradaJugador Aplicacion::armarEntrada(bool primerPaso) {
    EntradaJugador in;
    in.ejeX = (der_ ? 1.0 : 0.0) - (izq_ ? 1.0 : 0.0);
    in.arriba = arr_; in.abajo = abj_; in.correr = correr_;
    in.saltar = bufferSalto_ > 0.0;
    in.interactuar = primerPaso && pedirInteractuar_;
    in.habilidad = primerPaso && pedirHabilidad_;
    in.apuntando = mouseAbajo_;
    in.lanzar = primerPaso && pedirLanzar_;
    const Vector2D cam = nivel_->getCamara().getPosicion();
    in.mundoMouse = Vector2D(cam.x + mx_, cam.y + my_);
    return in;
}

void Aplicacion::actualizar(double dtReal) {
    tPantalla_ += dtReal;
    avisoSonido_ = std::max(0.0, avisoSonido_ - dtReal);
    if (estado_ != EstadoJuego::JUGANDO || !nivel_) return;

    acumulador_ += std::min(dtReal, 0.1);
    op_.pistaRestante = std::max(0.0, op_.pistaRestante - dtReal);
    bufferSalto_ = std::max(0.0, bufferSalto_ - dtReal);
    bool hubo = false;
    while (acumulador_ >= PASO) {
        const bool saltaba = bufferSalto_ > 0.0;
        nivel_->actualizar(PASO, armarEntrada(!hubo));
        if (saltaba && nivel_->getJugador() && !nivel_->getJugador()->estaEnSuelo()) bufferSalto_ = 0.0;   // ya saltó
        acumulador_ -= PASO;
        hubo = true;
    }
    if (hubo) { pedirInteractuar_ = pedirHabilidad_ = pedirLanzar_ = false; }
    revisarFinNivel();
    if (finPendiente_) {
        retardoFinal_ -= dtReal;
        if (retardoFinal_ <= 0.0) {
            const bool victoria = nivel_->esVictoria();
            const int num = nivel_->getNumero();
            ultimoResultado_ = gestor_.terminarNivel(num, victoria, nivel_->tiempoEmpleado());
            if (victoria) {
                int pts = 0;
                if (const NivelInfiltracion* n1 = nivel()) pts = n1->puntaje().total;
                if (const NivelHuida* n2 = nivel2()) pts = n2->puntaje().total;
                gestor_.sumarPuntaje(pts);
                if (num == 1) { resultadoN1_ = ultimoResultado_; puntajeN1_ = pts; }
            }
            avisoDesbloqueo_ = victoria && gestor_.consumirAvisoDesbloqueo();
            if (avisoDesbloqueo_) { guardarProgreso(); sonar(Sonido::DESBLOQUEO); }
            finPendiente_ = false;
            irA(victoria ? EstadoJuego::VICTORIA : EstadoJuego::DERROTA);
        }
    }
}

void Aplicacion::revisarFinNivel() {
    if (!finPendiente_ && nivel_->terminado()) { finPendiente_ = true; retardoFinal_ = nivel_->esVictoria() ? 1.2 : 1.6; }
}

// ---------------------------------------------------------------- dibujo
void Aplicacion::dibujar(Escena& e) const {
    e.limpiar();
    if (controles_) {
        dibujarFondoMenu(e, 0.72);
        dibujarControles(e);
    } else {
        switch (estado_) {
            case EstadoJuego::MENU: dibujarMenu(e); break;
            case EstadoJuego::SELECCION: dibujarSeleccion(e); break;
            case EstadoJuego::JUGANDO: dibujarNivelActual(e); break;
            case EstadoJuego::PAUSA: dibujarNivelActual(e); dibujarPausa(e); break;
            case EstadoJuego::VICTORIA: dibujarNivelActual(e); if (numeroNivel() == 2) dibujarFinal(e); else dibujarVictoria(e); break;
            case EstadoJuego::DERROTA: dibujarNivelActual(e); dibujarDerrota(e); break;
        }
    }
    dibujarAvisoSonido(e);
}

void Aplicacion::dibujarAvisoSonido(Escena& e) const {
    if (avisoSonido_ <= 0.0) return;
    const std::string t = !audioDisponible_ ? "Sin sonido: el juego se compiló sin Qt Multimedia"
                          : silencio_ ? "Sonido apagado  ·  M para activarlo" : "Sonido activado";
    const double a = std::min(1.0, avisoSonido_ / 0.4);           // se desvanece al final
    const double w = 14.0 * static_cast<double>(t.size()) * 0.62 + 48.0;
    e.rect(640 - w / 2, 600, w, 44, Color(10, 12, 26, static_cast<int>(215 * a)), Color(255, 255, 255, static_cast<int>(110 * a)), 1.5, 12);
    e.texto(640, 611, t, 19, Color(255, 255, 255, static_cast<int>(255 * a)), Alineacion::CENTRO, true);
}

void Aplicacion::dibujarNivelActual(Escena& e) const {
    if (const NivelInfiltracion* n1 = nivel()) dibujarNivel1(e, *n1, rec_, op_);
    else if (const NivelHuida* n2 = nivel2()) dibujarNivel2(e, *n2, rec_, op_);
}

void Aplicacion::dibujarFondoMenu(Escena& e, double oscuridad) const {
    Cmd& f = e.sprite("fondo1", 0, 0, W, H);          // el jardín (sala de abajo a la izquierda)
    f.sx = 0; f.sy = 720; f.sw = W; f.sh = H;
    e.rect(0, 0, W, H, Color(6, 8, 22, static_cast<int>(255 * oscuridad)));
}

void Aplicacion::dibujarBotones(Escena& e) const {
    const auto bs = botones();
    for (std::size_t i = 0; i < bs.size(); ++i) {
        const Boton& b = bs[i];
        if (b.texto.empty()) continue;
        const bool foco = static_cast<int>(i) == foco_;
        e.rect(b.x, b.y, b.w, b.h, foco ? Color(255, 196, 61, 235) : Color(24, 28, 52, 225), foco ? Color(255, 255, 255, 230) : Color(255, 255, 255, 90), foco ? 3 : 1.5, 12);
        e.texto(b.x + b.w / 2, b.y + b.h / 2 - 13, b.texto, 24, foco ? Color(20, 20, 30) : ui::TEXTO, Alineacion::CENTRO, true);
    }
}

void Aplicacion::dibujarPersonajeTarjeta(Escena& e, const std::string& clave, double cx, double pies, double escala) const {
    const HojaSprites* h = rec_.hoja(clave);
    if (!h) return;
    const CeldaSprite c = celdaDe(*h, "idle", tPantalla_);
    Cmd& s = e.sprite(clave, cx - h->piesX * escala, pies - h->piesY * escala, h->anchoCuadro * escala, h->altoCuadro * escala);
    s.sx = c.sx; s.sy = c.sy; s.sw = c.sw; s.sh = c.sh;
}

void Aplicacion::dibujarMenu(Escena& e) const {
    dibujarFondoMenu(e, 0.42);
    dibujarPersonajeTarjeta(e, "cartman", 190, 640, 1.9);
    dibujarPersonajeTarjeta(e, "butters", 1090, 640, 1.9);
    textoSombra(e, 640, 70, "LA ESPADA DE BOLÍVAR", 66, ui::ACENTO, Alineacion::CENTRO, true);
    textoSombra(e, 640, 156, "Una aventura en South Park", 30, ui::TEXTO, Alineacion::CENTRO);
    textoSombra(e, 640, 226, "4:45 p. m. Infíltrate en la Quinta, roba la espada y sal antes del cambio de guardia.", 19, ui::TEXTO_SUAVE, Alineacion::CENTRO);
    textoSombra(e, 640, 256, "Después, huye por las calles hasta el carro de escape... con todo el ejército detrás.", 19, ui::TEXTO_SUAVE, Alineacion::CENTRO);
    dibujarBotones(e);
    if (!errorCarga_.empty()) {
        e.rect(140, 600, 1000, 46, Color(90, 16, 20, 225), Color(255, 140, 140, 200), 1.5, 10);
        e.texto(640, 614, errorCarga_, 15, Color(255, 225, 225), Alineacion::CENTRO);
    } else if (!audioDisponible_)
        e.texto(640, 660, "Sin sonido: esta compilación no tiene el módulo Qt Multimedia (ver README).", 15, Color(255, 200, 120, 230), Alineacion::CENTRO);
    e.texto(640, 690, "Informática II · Equipo #29 · Juan Camilo Restrepo Cepeda · Dorian Restrepo Vélez", 14, Color(255, 255, 255, 170), Alineacion::CENTRO);
}

void Aplicacion::dibujarControles(Escena& e) const {
    ui::panel(e, 110, 16, 1060, 624);
    e.texto(640, 26, "CÓMO SE JUEGA", 34, ui::ACENTO, Alineacion::CENTRO, true);
    const char* lineas[][2] = {
        {"A / D  o  flechas", "Moverse"},
        {"Shift", "Correr (en el Nivel 1 hace más ruido)"},
        {"Espacio", "Saltar · en un toldo, salta cuando la lona esté más hundida: sales mucho más alto"},
        {"W / flecha arriba", "Subir por una escalera · en el aire con el paraguas: caer despacio"},
        {"S / flecha abajo", "Agacharse (sigilo; las balas rectas pasan por encima) o bajar escalera"},
        {"E", "Interactuar: armario, puerta con llave, vitrina, barricada"},
        {"Q", "Habilidad: papas de Cartman (fortachón) / capa de Butters (grito)"},
        {"Mouse (mantener)", "Nivel 1: apuntar; al soltar lanza una piedra para distraer"},
        {"H · P / Esc · M", "Pista del walkie-talkie · Pausa · Silenciar o activar el sonido"},
        {"F1 / F2", "Mostrar conos de visión / cajas de colisión"},
    };
    double y = 76;
    for (const auto& l : lineas) {
        e.texto(146, y, l[0], 17, ui::ACENTO, Alineacion::IZQ, true);
        e.texto(400, y, l[1], 17, ui::TEXTO);
        y += 26;
    }
    struct Bloque { const char* titulo; std::vector<const char*> reglas; };
    const Bloque bloques[] = {
        {"NIVEL 1 · Infiltración en la Quinta (4 minutos)",
         {"Toma la llave (alcoba), abre la puerta del comedor, rompe la vitrina y sal por el portón con la espada.",
          "Los guardias te ven en un cono y te oyen. Si dan la ALARMA, escóndete en un armario sin que te vean entrar.",
          "Tres capturas = derrota; cada captura resta 20 s. Los guardias aprenden de tus trucos con las piedras."}},
        {"NIVEL 2 · Huida por las calles",
         {"Corre a la derecha hasta el carro de escape. Detrás viene un frente de soldados: si te alcanza, pierdes.",
          "Balas de goma, latas de gas (te frenan y nublan la vista) y granadas. Tres impactos = se te cae la espada.",
          "Al final, el Comandante: cáele encima tres veces desde lo alto, rebotando en los toldos."}},
    };
    y += 8;
    for (const Bloque& bl : bloques) {
        e.texto(146, y, bl.titulo, 16, ui::ACENTO, Alineacion::IZQ, true);
        y += 22;
        for (const char* r : bl.reglas) for (const auto& l : ui::envolver(r, 112)) { e.texto(160, y, l, 15, ui::TEXTO_SUAVE); y += 19; }
        y += 8;
    }
    dibujarBotones(e);
}

void Aplicacion::dibujarSeleccion(Escena& e) const {
    dibujarFondoMenu(e, 0.6);
    textoSombra(e, 640, 40, "Elige a tu personaje", 44, ui::ACENTO, Alineacion::CENTRO, true);
    e.texto(640, 100, "El otro te ayuda por walkie-talkie con pistas (tecla H).", 18, ui::TEXTO_SUAVE, Alineacion::CENTRO);

    struct Tarjeta {
        double x; const char* nombre; const char* lema; const char* stats; std::vector<std::string> rasgos;
    };
    const Tarjeta t[2] = {
        {200, "Eric Cartman", "Fuerte, pero ruidoso.", "Salto 160 px   Velocidad 150   Ruido alto",
         {"Glotón: las papas (Q) lo vuelven fortachón 10 s: rompe la vitrina de un golpe, pero es más lento y más ruidoso.",
          "Berrinchudo: si lo descubren se enfurece 6 s: corre más, pero resbala."}},
        {680, "Butters Stotch", "Ágil y silencioso.", "Salto 200 px   Velocidad 200   Ruido bajo",
         {"Miedoso: tiembla cuando hay guardias cerca y su puntería se arruina.",
          "Alter ego: con la capa de aluminio (Q) es el Profesor Caos 8 s y su grito aturde a los guardias."}},
    };
    for (int i = 0; i < 2; ++i) {
        const bool sel = eleccion_ == i;
        const Tarjeta& c = t[i];
        e.rect(c.x, 150, 400, 440, sel ? Color(32, 38, 70, 240) : Color(14, 16, 30, 215), sel ? ui::ACENTO : Color(255, 255, 255, 80), sel ? 4 : 1.5, 16);
        std::string clave = i == 0 ? (gestor_.getSkin() == SkinPersonaje::DICTADOR ? "cartman_dictador" : "cartman") : "butters";
        dibujarPersonajeTarjeta(e, clave, c.x + 200, 360, 1.7);
        e.texto(c.x + 200, 372, c.nombre, 30, ui::TEXTO, Alineacion::CENTRO, true);
        e.texto(c.x + 200, 410, c.lema, 18, ui::ACENTO, Alineacion::CENTRO);
        e.texto(c.x + 200, 438, c.stats, 15, ui::TEXTO_SUAVE, Alineacion::CENTRO);
        double y = 472;
        for (const std::string& r : c.rasgos) for (const auto& l : ui::envolver(r, 46)) { e.texto(c.x + 24, y, l, 15, ui::TEXTO); y += 19; }
    }
    // atuendo secreto: solo aparece si ya está desbloqueado
    if (eleccion_ == 0 && gestor_.getProgreso().puedeUsar(TipoPersonaje::CARTMAN, SkinPersonaje::DICTADOR))
        e.texto(400, 596, std::string("T: cambiar atuendo (ahora: ") + (gestor_.getSkin() == SkinPersonaje::DICTADOR ? "Dictador" : "Normal") + ")", 16, ui::ACENTO, Alineacion::CENTRO, true);
    e.texto(880, 596, "Izquierda / Derecha: personaje  ·  Arriba / Abajo: dificultad  ·  Enter: jugar", 14, ui::TEXTO_SUAVE, Alineacion::CENTRO);
    e.texto(1065, 680, PerfilDificultad::descripcion(gestor_.getDificultad()), 12, ui::TEXTO_SUAVE, Alineacion::CENTRO);
    dibujarBotones(e);
}

void Aplicacion::dibujarPausa(Escena& e) const {
    e.rect(0, 0, W, H, Color(5, 6, 16, 160));
    ui::panel(e, 430, 170, 420, 380);
    e.texto(640, 190, "PAUSA", 44, ui::ACENTO, Alineacion::CENTRO, true);
    dibujarBotones(e);
}

void Aplicacion::dibujarVictoria(Escena& e) const {
    e.rect(0, 0, W, H, Color(5, 6, 16, 175));
    ui::panel(e, 330, 36, 620, 570);
    textoSombra(e, 640, 52, "¡NIVEL 1 COMPLETADO!", 42, ui::ACENTO, Alineacion::CENTRO, true);
    e.texto(640, 108, "La espada de Bolívar es tuya... ahora hay que escapar.", 20, ui::TEXTO, Alineacion::CENTRO);
    const NivelInfiltracion* n = nivel();
    if (!n) return;
    const DesglosePuntaje& p = n->puntaje();
    const std::pair<std::string, int> filas[] = {
        {"Puntos base", p.base}, {"Tiempo restante", p.tiempo}, {"Sin disparar la alarma", p.sinAlarma},
        {"Bolsas de papas (" + std::to_string(n->papasRecogidas()) + "/" + std::to_string(n->papasTotales()) + ")", p.papas},
        {"Todas las papas", p.bonusPapas},
    };
    double y = 156;
    for (const auto& f : filas) {
        e.texto(380, y, f.first, 20, ui::TEXTO_SUAVE);
        e.texto(900, y, (f.second > 0 ? "+" : "") + std::to_string(f.second), 20, f.second > 0 ? ui::VERDE : ui::TEXTO_SUAVE, Alineacion::DER, true);
        y += 32;
    }
    e.linea(380, y + 4, 900, y + 4, Color(255, 255, 255, 120), 1.5);
    e.texto(380, y + 14, "TOTAL", 28, ui::TEXTO, Alineacion::IZQ, true);
    e.texto(900, y + 14, std::to_string(p.total), 28, ui::ACENTO, Alineacion::DER, true);
    y += 66;
    e.texto(380, y, "Tiempo empleado: " + ui::tiempoMMSS(ultimoResultado_.tiempoEmpleado) + "  (incluye penalizaciones)" +
                        (ultimoResultado_.esRecord ? "   ¡RÉCORD!" : ""), 17, ultimoResultado_.esRecord ? ui::ACENTO : ui::TEXTO_SUAVE);
    e.texto(380, y + 24, "Capturas: " + std::to_string(n->getCapturas()) + " / " + std::to_string(Const::CAPTURAS_MAX) +
                        "      Alarmas: " + std::to_string(n->alarmasDisparadas()), 17, ui::TEXTO_SUAVE);
    if (avisoDesbloqueo_) {
        e.rect(360, y + 62, 560, 82, Color(60, 44, 8, 235), ui::ACENTO, 2.5, 12);
        e.texto(640, y + 72, "¡Desbloqueaste un atuendo secreto de Cartman!", 19, ui::ACENTO, Alineacion::CENTRO, true);
        e.texto(640, y + 102, "Búscalo en la selección de personaje (tecla T).", 17, ui::TEXTO, Alineacion::CENTRO);
    } else {
        e.texto(640, y + 66, "Sigue el Nivel 2: Huida por las calles.", 18, ui::TEXTO, Alineacion::CENTRO, true);
        e.texto(640, y + 92, "Los soldados ya vienen: corre hasta el carro de escape sin soltar la espada.", 16, ui::TEXTO_SUAVE, Alineacion::CENTRO);
    }
    dibujarBotones(e);
}

void Aplicacion::dibujarFinal(Escena& e) const {
    e.rect(0, 0, W, H, Color(5, 6, 16, 175));
    ui::panel(e, 300, 24, 680, 590);
    textoSombra(e, 640, 40, "¡ESCAPARON CON LA ESPADA!", 36, ui::ACENTO, Alineacion::CENTRO, true);
    e.texto(640, 90, "La espada de Bolívar llegó al carro. ¡Fin de la aventura!", 18, ui::TEXTO, Alineacion::CENTRO);
    const NivelHuida* n = nivel2();
    if (!n) return;
    const DesglosePuntaje2& p = n->puntaje();
    const std::pair<std::string, int> filas[] = {
        {"Puntos base", p.base}, {"Rapidez (menos de 2:00)", p.tiempo}, {"Nunca soltaste la espada", p.espada},
        {"Bolsas de papas (" + std::to_string(n->getPapasRecogidas()) + "/" + std::to_string(n->getPapasTotales()) + ")", p.papas},
        {"Venciste al Comandante", p.comandante}, {"…en menos de " + std::to_string(static_cast<int>(Const::COMANDANTE_RAPIDO_S)) + " s", p.comandanteRapido},
    };
    double y = 128;
    for (const auto& f : filas) {
        e.texto(350, y, f.first, 19, ui::TEXTO_SUAVE);
        e.texto(930, y, (f.second > 0 ? "+" : "") + std::to_string(f.second), 19, f.second > 0 ? ui::VERDE : ui::TEXTO_SUAVE, Alineacion::DER, true);
        y += 29;
    }
    e.linea(350, y + 4, 930, y + 4, Color(255, 255, 255, 120), 1.5);
    e.texto(350, y + 12, "Nivel 2", 22, ui::TEXTO, Alineacion::IZQ, true);
    e.texto(930, y + 12, std::to_string(p.total), 22, ui::ACENTO, Alineacion::DER, true);
    e.texto(350, y + 42, "Nivel 1", 19, ui::TEXTO_SUAVE);
    e.texto(930, y + 42, std::to_string(puntajeN1_), 19, ui::TEXTO_SUAVE, Alineacion::DER);
    e.texto(350, y + 72, "PUNTAJE DE LA PARTIDA", 26, ui::TEXTO, Alineacion::IZQ, true);
    e.texto(930, y + 72, std::to_string(gestor_.getPuntaje()), 26, ui::ACENTO, Alineacion::DER, true);
    y += 120;
    auto tiempoTxt = [](const ResultadoNivel& r) { return ui::tiempoMMSS(r.tiempoEmpleado) + (r.esRecord ? " (récord)" : ""); };
    e.texto(640, y, "Nivel 1: " + (resultadoN1_.completado ? tiempoTxt(resultadoN1_) : std::string("—")) + "      Nivel 2: " +
                        tiempoTxt(ultimoResultado_) + "      " + textoEspadaSoltada(n->vecesSoltoEspada()),
            16, ui::TEXTO_SUAVE, Alineacion::CENTRO);
    if (avisoDesbloqueo_) {
        e.rect(330, y + 30, 620, 82, Color(60, 44, 8, 235), ui::ACENTO, 2.5, 12);
        e.texto(640, y + 40, "¡Desbloqueaste un atuendo secreto de Cartman!", 20, ui::ACENTO, Alineacion::CENTRO, true);
        e.texto(640, y + 72, "Búscalo en la selección de personaje (tecla T).", 17, ui::TEXTO, Alineacion::CENTRO);
    } else {
        e.texto(640, y + 44, "Gracias por jugar.  Informática II · Equipo #29", 16, ui::TEXTO_SUAVE, Alineacion::CENTRO);
    }
    dibujarBotones(e);
}

void Aplicacion::dibujarDerrota(Escena& e) const {
    e.rect(0, 0, W, H, Color(30, 4, 4, 185));
    ui::panel(e, 330, 110, 620, 380);
    textoSombra(e, 640, 134, "MISIÓN FALLIDA", 46, ui::ROJO, Alineacion::CENTRO, true);
    if (const NivelHuida* n2 = nivel2()) {
        e.texto(640, 204, n2->razonDerrota(), 22, ui::TEXTO, Alineacion::CENTRO);
        char b[160];
        std::snprintf(b, sizeof b, "Llegaste a %d m de %d m.   ", static_cast<int>(n2->getDistanciaRecorrida() / 100.0),
                      static_cast<int>(n2->getDistanciaMeta() / 100.0));
        e.texto(640, 246, b + textoEspadaSoltada(n2->vecesSoltoEspada()) + ".", 18, ui::TEXTO_SUAVE, Alineacion::CENTRO);
        double y = 300;
        for (const auto& l : ui::envolver("No te detengas: el frente de soldados avanza cada vez más rápido. Agáchate para esquivar las balas y usa los toldos para subir a los tejados.", 60)) {
            e.texto(640, y, l, 17, ui::TEXTO_SUAVE, Alineacion::CENTRO); y += 22;
        }
        e.texto(640, y + 14, "Reintentar repite solo la huida: el Nivel 1 de esta partida ya está superado.", 16, ui::TEXTO_SUAVE, Alineacion::CENTRO);
        dibujarBotones(e);
        return;
    }
    const NivelInfiltracion* n = nivel();
    if (n) e.texto(640, 204, n->razonDerrota(), 22, ui::TEXTO, Alineacion::CENTRO);
    if (n) e.texto(640, 246, "Capturas: " + std::to_string(n->getCapturas()) + " / " + std::to_string(Const::CAPTURAS_MAX), 18, ui::TEXTO_SUAVE, Alineacion::CENTRO);
    const MemoriaAgente& mem = gestor_.getMemoriaGuardias();
    char b[160];
    std::snprintf(b, sizeof b, "Los guardias recuerdan: probabilidad de que una piedra sea una distracción = %d %%", static_cast<int>(mem.pDistraccion * 100.0 + 0.5));
    double y = 300;
    for (const auto& l : ui::envolver(b, 60)) { e.texto(640, y, l, 17, ui::TEXTO_SUAVE, Alineacion::CENTRO); y += 22; }
    e.texto(640, y + 14, "Ellos aprenden de tus trucos: cambia de estrategia en el siguiente intento.", 17, ui::TEXTO_SUAVE, Alineacion::CENTRO);
    dibujarBotones(e);
}

// ---------------------------------------------------------------- sonido
std::vector<EventoSonido> Aplicacion::tomarSonidos() {
    std::vector<EventoSonido> todos;
    todos.swap(sonidos_);
    if (nivel_) for (const EventoSonido& ev : nivel_->tomarSonidos()) todos.push_back(ev);
    if (silencio_) return {};
    // el mismo efecto pedido varias veces en un cuadro suena una sola vez, al volumen mayor
    std::vector<EventoSonido> r;
    for (const EventoSonido& ev : todos) {
        auto it = std::find_if(r.begin(), r.end(), [&](const EventoSonido& x) { return x.id == ev.id; });
        if (it == r.end()) r.push_back(ev);
        else it->volumen = std::max(it->volumen, ev.volumen);
    }
    return r;
}

EstadoAudio Aplicacion::estadoAudio() const {
    EstadoAudio a;
    a.silencio = silencio_;
    switch (estado_) {
        case EstadoJuego::MENU:
        case EstadoJuego::SELECCION:
            a.musica = Musica::MENU;
            break;
        case EstadoJuego::JUGANDO:
        case EstadoJuego::PAUSA:
            if (!nivel_) { a.musica = Musica::MENU; break; }
            if (nivel_->terminado()) {                                // ya se sabe el final: suena antes de la pantalla
                a.musica = nivel_->esVictoria() ? Musica::VICTORIA : Musica::DERROTA;
                break;
            }
            nivel_->estadoAudio(a);
            if (estado_ == EstadoJuego::PAUSA || controles_) {         // en la pausa la música baja y los bucles callan
                a.volumenMusica = 0.35;
                a.bucles.fill(0.0);
            }
            break;
        case EstadoJuego::VICTORIA: a.musica = Musica::VICTORIA; break;
        case EstadoJuego::DERROTA: a.musica = Musica::DERROTA; break;
    }
    return a;
}

// ---------------------------------------------------------------- dificultad del Nivel 1
// Con las flechas sube o baja sin dar la vuelta; con el clic en el botón pasa a la siguiente (y vuelve a Fácil).
void Aplicacion::cambiarDificultad(int paso, bool circular) {
    int d = static_cast<int>(gestor_.getDificultad()) + paso;
    if (circular) d = (d + 3) % 3;
    else d = std::clamp(d, 0, 2);
    if (d != static_cast<int>(gestor_.getDificultad())) sonar(Sonido::MENU_MOVER);
    gestor_.setDificultad(static_cast<Dificultad>(d));
}
