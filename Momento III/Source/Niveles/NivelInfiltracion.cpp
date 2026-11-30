#include "NivelInfiltracion.h"
#include "../nucleo/Errores.h"
#include <algorithm>
#include <cmath>
#include "../personajes/Butters.h"
#include "../personajes/Cartman.h"

namespace {
constexpr double PI = 3.14159265358979323846;
constexpr double MARGEN_ITEM = 10.0;
Vector2D torsoDe(const Jugador& j) { return {j.getPosicion().x, j.getPosicion().y - j.getAlto() * 0.5}; }
}  // namespace

NivelInfiltracion::NivelInfiltracion()
    : Nivel(1, Const::DURACION_NIVEL1, ModoVista::SALA_FIJA, Rectangulo(0, 0, 5120, 1440)),
      alarma(Const::DURACION_ALARMA) {}

NivelInfiltracion::~NivelInfiltracion() = default;

// =============================================================================================
// Inicialización
// =============================================================================================
bool NivelInfiltracion::inicializar(const std::string& rutaJson, std::unique_ptr<Jugador> j, MemoriaAgente* memoria,
                                    std::string* error) {
    if (!mapa.cargar(rutaJson, error)) return false;
    controlador_.setMapa(&mapa);
    rutaJson_ = rutaJson;
    memoria_ = memoria;
    jugador = std::move(j);

    enemigos.clear(); objetos.clear(); proyectiles.clear();
    guardias_.clear(); inicioGuardias_.clear(); rutasGuardias_.clear();
    items_.clear(); candelabros_.clear(); escondites_.clear();
    reflector_ = nullptr; pisoEncerado_ = nullptr; vitrina = nullptr; esconditeActual_ = nullptr;
    ondas_.clear(); mensajes_.clear(); trayectoria_.clear();
    estado_ = EstadoNivel1::EN_CURSO;
    capturas = 0; nivelAlerta = 0; espadaObtenida = false; puertaAbierta_ = false;
    alarmaActiva_ = false; alarmasDisparadas_ = 0; enfriamientoAlarma_ = 0.0; vistoDuranteAlarma_ = false;
    papasRecogidas_ = 0; papasTotales_ = 0; invulnerable_ = 0.0; tiempoMundo_ = 0.0; carga_ = 0.0; apuntando_ = false;
    reloj.reiniciar(Const::DURACION_NIVEL1);
    alarma.reiniciar(Const::DURACION_ALARMA);
    completado_ = false;

    try {                                          // un candelabro con cuerda de largo 0, por ejemplo, lanza ErrorParametro
        crearObjetos(mapa.datos());
    } catch (const ErrorJuego& e) {
        if (error) *error = std::string("Nivel 1 (") + rutaJson.substr(rutaJson.find_last_of("/\\") + 1) + "): " + e.what();
        return false;
    }
    jugador->setPosicion(spawn_);
    jugador->setSueloY(spawn_.y);
    crearGuardias(mapa.datos());
    camara.seguir(*jugador);
    checkpoint_ = spawn_;
    salaCheckpoint_ = camara.getSalaActual();
    sonidos_.clear();
    sonidosJugador_.reiniciar(*jugador);
    iconos_.clear();
    enfriaSospecha_ = enfriaAlerta_ = 0.0;
    mensaje("Son las 4:45 p.m. Tienes 4 minutos: consigue la llave, rompe la vitrina y sal con la espada.", 6.0);
    return true;
}

void NivelInfiltracion::crearObjetos(const Json& datos) {
    const Json& os = datos["objetos"];
    for (std::size_t i = 0; i < os.tam(); ++i) {
        const Json& o = os[i];
        const std::string t = o["tipo"].texto();
        const Vector2D p(o["x"].num(), o["y"].num());
        auto agregarItem = [&](TipoItem ti) {
            auto it = std::make_unique<Item>(ti, p);
            items_.push_back(it.get());
            objetos.push_back(std::move(it));
        };
        if (t == "spawn_jugador") spawn_ = p;
        else if (t == "piedra") agregarItem(TipoItem::PIEDRA);
        else if (t == "llave") agregarItem(TipoItem::LLAVE);
        else if (t == "capa_aluminio") agregarItem(TipoItem::CAPA_ALUMINIO);
        else if (t == "pasabocas") { agregarItem(TipoItem::PASABOCAS); ++papasTotales_; }
        else if (t == "candelabro") {
            auto c = std::make_unique<Candelabro>(p, o["longitud"].num(160), o["theta0_grados"].num(8) * PI / 180.0);
            candelabros_.push_back(c.get());
            objetos.push_back(std::move(c));
        } else if (t == "reflector") {
            const Vector2D piv(o["pivote"][0].num(40), o["pivote"][1].num(40));
            auto r = std::make_unique<Reflector>(p, piv, o["omega0"].num(0.6), o["alfa_alarma"].num(0.4));
            reflector_ = r.get();
            objetos.push_back(std::move(r));
        } else if (t == "armario") {
            auto e = std::make_unique<Escondite>(p);
            escondites_.push_back(e.get());
            objetos.push_back(std::move(e));
        } else if (t == "vitrina") {
            auto v = std::make_unique<Vitrina>(p);
            vitrina = v.get();
            objetos.push_back(std::move(v));
        }
    }
    if (const Colision* puerta = mapa.buscarColision("puerta con llave")) cajaPuerta_ = puerta->caja;
    for (const Colision& c : mapa.colisiones())
        if (c.tipo == TipoTile::ENCERADO && !pisoEncerado_) {
            auto pe = std::make_unique<PisoEncerado>(c.caja);
            pisoEncerado_ = pe.get();
            objetos.push_back(std::move(pe));
        }
    if (!pisoEncerado_) {                                   // por si el JSON no trae piso encerado
        auto pe = std::make_unique<PisoEncerado>(Rectangulo(-100, -100, 1, 1));
        pisoEncerado_ = pe.get();
        objetos.push_back(std::move(pe));
    }
}

Policia* NivelInfiltracion::crearGuardia(std::vector<Vector2D> ruta, bool invertir) {
    if (ruta.empty()) return nullptr;
    // el guardia que arranca encima del jugador empieza su ronda por el otro extremo
    if (invertir && ruta.size() >= 2 && ruta.front().distancia(spawn_) < 250.0) std::reverse(ruta.begin(), ruta.end());
    auto g = std::make_unique<Policia>(ruta);
    g->setObjetivo(jugador.get());
    g->conectarMemoria(memoria_);
    g->setControlExterno(true);
    g->getAgente()->percepcion.mapa = &mapa;
    g->getAgente()->ultimoIndiceRonda = g->getIndiceRuta();
    perfil_.aplicar(*g->getAgente());                                  // la dificultad elegida
    Policia* raw = g.get();
    guardias_.push_back(raw);
    inicioGuardias_.push_back(raw->getPosicion());
    rutasGuardias_.push_back(ruta);
    enemigos.push_back(std::move(g));
    return raw;
}

void NivelInfiltracion::crearGuardias(const Json& datos) {
    const Json& rs = datos["rutas_patrulla"];
    for (std::size_t i = 0; i < rs.tam(); ++i) {
        std::vector<Vector2D> ruta;
        const Json& pts = rs[i]["puntos"];
        for (std::size_t k = 0; k < pts.tam(); ++k) ruta.emplace_back(pts[k][0].num(), pts[k][1].num());
        crearGuardia(ruta, true);
    }
}

void NivelInfiltracion::teletransportarJugador(const Vector2D& pies) {
    jugador->setEnEscalera(false);
    controlador_.olvidarEscalera();
    jugador->setPosicion(pies);
    jugador->setVelocidad({0.0, 0.0});
    jugador->caer();
    camara.seguir(*jugador);
}

// =============================================================================================
// Un cuadro
// =============================================================================================
void NivelInfiltracion::actualizar(double dt, const EntradaJugador& in) {
    for (auto& m : mensajes_) m.restante -= dt;
    while (!mensajes_.empty() && mensajes_.front().restante <= 0.0) mensajes_.pop_front();
    for (auto& o : ondas_) o.edad += dt;
    ondas_.erase(std::remove_if(ondas_.begin(), ondas_.end(), [](const OndaRuido& o) { return o.edad >= o.duracion; }), ondas_.end());
    if (estado_ != EstadoNivel1::EN_CURSO || !jugador) return;

    observarJugador();                                                // pasos, saltos, armario… del cuadro anterior
    enfriaSospecha_ = std::max(0.0, enfriaSospecha_ - dt);
    enfriaAlerta_ = std::max(0.0, enfriaAlerta_ - dt);
    tiempoMundo_ += dt;
    reloj.actualizar(dt);
    invulnerable_ = std::max(0.0, invulnerable_ - dt);
    enfriamientoAlarma_ = std::max(0.0, enfriamientoAlarma_ - dt);
    avisoSalida_ = std::max(0.0, avisoSalida_ - dt);
    if (reloj.haExpirado()) { terminar(EstadoNivel1::DERROTA_TIEMPO); return; }

    // 1. jugador
    actualizarJugador(in, dt);
    actualizarLanzamiento(in, dt);
    recogerItems();

    // 2. objetos físicos del nivel
    for (Candelabro* c : candelabros_) c->actualizar(dt);
    if (reflector_) reflector_->actualizar(dt);
    actualizarProyectiles(dt);

    // 3. ruidos → guardias
    publicarRuidosJugador(dt);
    actualizarGuardias(dt);
    if (estado_ != EstadoNivel1::EN_CURSO) return;
    actualizarReflector();
    actualizarAlarma(dt);

    // 4. rasgos que dependen de los guardias
    if (auto* b = dynamic_cast<Butters*>(jugador.get())) {
        double dmin = 1e9;
        for (const Policia* g : guardias_) {
            double d = g->getPosicion().distancia(jugador->getPosicion());
            if (g->getAgente()->icono() == IconoAgente::ALERTA) d *= 0.5;       // un guardia en alerta lo pone peor
            dmin = std::min(dmin, d);
        }
        b->ponerseNervioso(dmin);
    }

    // 5. cámara por sala y punto seguro
    camara.seguir(*jugador);
    const auto sala = camara.getSalaActual();
    if (sala != salaCheckpoint_ && jugador->estaEnSuelo() && !alarmaActiva_ && !vistoEsteCuadro_) {
        checkpoint_ = jugador->getPosicion();
        salaCheckpoint_ = sala;
    }

    // 6. victoria: llegar al portón con la espada
    if (const ZonaMapa* z = mapa.zona("salida_porton")) {
        if (z->area.intersecta(jugador->getCaja())) {
            if (espadaObtenida) { terminar(EstadoNivel1::VICTORIA); return; }
            if (avisoSalida_ <= 0.0) { mensaje("Aún no tienes la espada de Bolívar."); avisoSalida_ = 5.0; }
        }
    }
    bus.limpiar();
}

// =============================================================================================
// Jugador: entrada, físicas y colisiones
// =============================================================================================
void NivelInfiltracion::actualizarJugador(const EntradaJugador& in, double dt) {
    Jugador& j = *jugador;
    if (in.interactuar) interactuar();
    if (in.habilidad) usarHabilidad();
    if (!j.estaVivo()) return;
    if (j.estaEscondido()) { j.mover({0.0, 0.0}, dt); j.actualizar(dt); return; }

    controlador_.avanzar(j, in, dt, pisoEncerado_);               // suelo, fricción, salto, escaleras y colisiones
}

// =============================================================================================
// Interacciones: armarios, puerta con llave, vitrina, habilidad, objetos
// =============================================================================================
bool NivelInfiltracion::cerca(const Vector2D& pies, double alcance) const {
    const Vector2D p = jugador->getPosicion();
    return std::fabs(p.x - pies.x) <= alcance && std::fabs(p.y - pies.y) <= 60.0;
}

void NivelInfiltracion::interactuar() {
    Jugador& j = *jugador;
    if (!j.estaVivo()) return;
    if (j.estaEscondido()) {                                          // salir del armario
        if (esconditeActual_) esconditeActual_->salir(j);
        esconditeActual_ = nullptr;
        mensaje("Sales del armario.");
        return;
    }
    // vitrina: cada golpe hace un ruido de vidrio
    if (vitrina && !vitrina->estaRota() && cerca(vitrina->getPosicion(), Const::ALCANCE_INTERACCION + 40.0)) {
        const bool rompio = j.golpearVitrina(*vitrina);
        sonar(rompio ? Sonido::VIDRIO_ROTO : Sonido::VIDRIO_GOLPE);
        if (rompio) {
            auto it = std::make_unique<Item>(TipoItem::ESPADA, vitrina->getPosicion());
            items_.push_back(it.get());
            objetos.push_back(std::move(it));
            mensaje("¡CRASH! La vitrina se rompió. ¡Toma la espada de Bolívar!", 4.5);
        } else {
            mensaje("¡Crack! La vitrina aguanta un golpe más... (el vidrio se oye lejos)", 3.0);
        }
        return;
    }
    // puerta con llave
    if (!puertaAbierta_) {
        const Vector2D centroPuerta(cajaPuerta_.x + cajaPuerta_.ancho / 2.0, cajaPuerta_.abajo());
        if (cerca(centroPuerta, Const::ALCANCE_INTERACCION + 30.0)) {
            if (j.consumir(TipoItem::LLAVE)) {
                puertaAbierta_ = true;
                mapa.setActiva("puerta con llave", false);
                sonar(Sonido::PUERTA_LLAVE);
                mensaje("Abres la puerta de la sala de la espada.");
            } else {
                mensaje("La puerta está cerrada con llave. La llave está en la alcoba.");
            }
            return;
        }
    }
    // armario
    for (Escondite* e : escondites_) {
        if (cerca(e->getPosicion(), 60.0) && !e->estaOcupado()) {
            if (e->entrar(j, vistoEsteCuadro_)) {
                esconditeActual_ = e;
                mensaje(vistoEsteCuadro_ ? "¡Un guardia te vio entrar al armario!" : "Estás escondido. Pulsa E para salir.");
            }
            return;
        }
    }
}

void NivelInfiltracion::usarHabilidad() {
    Jugador& j = *jugador;
    if (auto* c = dynamic_cast<Cartman*>(&j)) {
        if (j.cantidad(TipoItem::PASABOCAS) > 0) { c->usarHabilidad(); mensaje("¡Cartman se comió las papas: fortachón 10 s!"); }
        else mensaje("No tienes papas para comer.");
    } else if (auto* b = dynamic_cast<Butters*>(&j)) {
        if (j.cantidad(TipoItem::CAPA_ALUMINIO) > 0) {
            b->usarHabilidad();
            std::vector<Enemigo*> es;
            for (Policia* g : guardias_) es.push_back(g);
            const int n = b->gritoAlterEgo(es);
            mensaje(n > 0 ? "¡Profesor Caos! Su grito dejó quietos a " + std::to_string(n) + " guardia(s)." : "¡Profesor Caos!");
        } else mensaje("Necesitas la capa de aluminio.");
    }
}

void NivelInfiltracion::recogerItems() {
    Jugador& j = *jugador;
    if (!j.estaVivo() || j.estaEscondido()) return;
    Rectangulo c = j.getCaja();
    c.x -= MARGEN_ITEM; c.y -= MARGEN_ITEM; c.ancho += 2 * MARGEN_ITEM; c.alto += 2 * MARGEN_ITEM;
    for (Item* it : items_) {
        if (!it->estaActivo() || !it->getCaja().intersecta(c)) continue;
        const TipoItem t = it->getTipoItem();
        it->alInteractuar(j);
        sonar(Sonido::RECOGER, t == TipoItem::PIEDRA ? 0.6 : 1.0);
        bool seguro = jugador->estaEnSuelo() && !alarmaActiva_ && !vistoEsteCuadro_;
        switch (t) {
            case TipoItem::LLAVE:
                mensaje("¡Tienes la llave de la sala de la espada! Bájala al comedor.", 4.5);
                if (seguro) { checkpoint_ = j.getPosicion(); }
                break;
            case TipoItem::ESPADA:
                espadaObtenida = true;
                mensaje("¡LA ESPADA DE BOLÍVAR! Corre al portón antes de que cambien la guardia.", 5.0);
                if (seguro) { checkpoint_ = j.getPosicion(); }
                break;
            case TipoItem::PASABOCAS:
                ++papasRecogidas_;
                mensaje(dynamic_cast<Cartman*>(&j) ? "Bolsa de papas. Pulsa Q para comerla (fortachón)." : "Bolsa de papas (+puntos).");
                break;
            case TipoItem::CAPA_ALUMINIO:
                mensaje(dynamic_cast<Butters*>(&j) ? "Capa de aluminio. Pulsa Q: ¡Profesor Caos!" : "Una capa de aluminio (sirve a Butters).");
                break;
            case TipoItem::PIEDRA: mensaje("Piedra (" + std::to_string(j.cantidad(TipoItem::PIEDRA)) + ")", 1.5); break;
            default: break;
        }
    }
}

// =============================================================================================
// Lanzar piedras
// =============================================================================================
void NivelInfiltracion::actualizarLanzamiento(const EntradaJugador& in, double dt) {
    Jugador& j = *jugador;
    trayectoria_.clear();
    if (!j.estaVivo() || j.estaEscondido() || j.estaEnEscalera()) { carga_ = 0.0; apuntando_ = false; return; }
    apuntando_ = in.apuntando && j.cantidad(TipoItem::PIEDRA) > 0;
    if (in.apuntando) j.setMirandoDerecha(in.mundoMouse.x >= j.getPosicion().x);       // mira hacia donde apunta
    if (in.apuntando) carga_ = std::min(1.0, carga_ + dt / Const::CARGA_LANZAMIENTO_S);

    const Vector2D mano(j.getPosicion().x, j.getPosicion().y - j.getAlto() * 0.75);
    if (in.lanzar) {
        const Vector2D dir = in.mundoMouse - mano;
        if (auto p = j.lanzarObjeto(dir, std::max(0.1, carga_))) {
            proyectiles.push_back(std::move(p));
            sonar(Sonido::LANZAR, 0.6 + 0.4 * carga_);
        } else {
            mensaje("No tienes piedras.", 2.0);
        }
        carga_ = 0.0;
        apuntando_ = false;
        return;
    }
    if (!in.apuntando) carga_ = 0.0;

    if (apuntando_) {                                                 // trayectoria prevista (sin temblor)
        Vector2D pos = mano, v = j.velocidadDeLanzamiento(in.mundoMouse - mano, carga_, false);
        const double h = 0.03;
        for (int k = 0; k < 70; ++k) {
            v.y += Const::G * h;
            pos += v * h;
            const bool choca = mapa.chocaSolido(Rectangulo(pos.x - 5, pos.y - 5, 10, 10)) != nullptr;
            const Soporte s = mapa.soporteBajoPies(pos.x - 4, pos.x + 4, pos.y - 6.0, 1.0);
            if (k % 2 == 0) trayectoria_.push_back(pos);
            if (choca || (v.y > 0.0 && s.hay && pos.y >= s.y)) { trayectoria_.push_back(pos); break; }
        }
    }
}

void NivelInfiltracion::actualizarProyectiles(double dt) {
    for (auto it = proyectiles.begin(); it != proyectiles.end();) {
        auto* p = dynamic_cast<ProyectilParabolico*>(it->get());
        if (!p || !p->estaActivo()) { it = proyectiles.erase(it); continue; }
        Vector2D pos = p->getPosicion();
        const Soporte s = mapa.soporteBajoPies(pos.x - 6, pos.x + 6, pos.y, 2.0);
        p->fijarSuelo(s.hay ? s.y : mapa.altoPx() + 800.0);
        p->actualizar(dt);

        // muros y techos
        if (const Colision* r = mapa.chocaSolido(p->getCaja())) {
            const Rectangulo c = p->getCaja();
            const double ox = std::min(c.derecha(), r->caja.derecha()) - std::max(c.x, r->caja.x);
            const double oy = std::min(c.abajo(), r->caja.abajo()) - std::max(c.y, r->caja.y);
            const Vector2D q = p->getPosicion();
            if (ox < oy) p->colisionarPared(c.centro().x < r->caja.centro().x ? r->caja.x - c.ancho / 2.0 - 0.5
                                                                                 : r->caja.derecha() + c.ancho / 2.0 + 0.5);
            else if (c.centro().y > r->caja.centro().y) p->colisionarTecho(r->caja.abajo() + c.alto + 0.5);
            else p->fijarSuelo(r->caja.y), (void)q;
            if (ox < oy) {
                EventoRuido e; e.origen = p->getPosicion(); e.tipo = TipoRuido::OBJETO_LANZADO; e.intensidad = 0.6; e.fuente = jugador.get();
                bus.publicar(e); agregarOnda(e);
                sonarEn(Sonido::PIEDRA_REBOTE, e.origen, 0.7);
            }
        }
        if (p->hayImpactoNuevo()) {
            EventoRuido e = p->generarRuido();
            e.fuente = jugador.get();
            if (e.esAudible()) {
                bus.publicar(e); agregarOnda(e);
                sonarEn(Sonido::PIEDRA_REBOTE, e.origen, std::clamp((e.intensidad - 0.3) / 1.0, 0.25, 1.0));
            }
        }
        // una piedra que golpea un candelabro lo mece más fuerte
        for (Candelabro* c : candelabros_)
            if (c->posicionLuz().distancia(p->getPosicion()) < 40.0) c->golpear(0.35);

        const bool fuera = p->getPosicion().y > mapa.altoPx() + 200.0;
        if (fuera) { p->desactivar(); it = proyectiles.erase(it); continue; }
        if (p->estaEnReposo()) {                                      // se quedó quieta: se puede volver a recoger
            auto item = std::make_unique<Item>(TipoItem::PIEDRA, p->getPosicion());
            items_.push_back(item.get());
            objetos.push_back(std::move(item));
            it = proyectiles.erase(it);
            continue;
        }
        ++it;
    }
}

// =============================================================================================
// Ruidos, guardias, reflector y alarma
// =============================================================================================
void NivelInfiltracion::agregarOnda(const EventoRuido& e) {
    if (ondas_.size() > 24) ondas_.erase(ondas_.begin());
    OndaRuido o;
    o.pos = Vector2D(e.origen.x, e.origen.y - 10.0);
    o.radioMax = e.alcance();
    o.tipo = e.tipo;
    o.duracion = e.tipo == TipoRuido::PASOS ? 0.5 : 0.8;
    ondas_.push_back(o);
}

void NivelInfiltracion::publicarRuidosJugador(double dt) {
    const EventoRuido paso = jugador->emitirRuido();
    if (paso.esAudible()) {
        bus.publicar(paso);
        relojPasos_ -= dt;
        if (relojPasos_ <= 0.0) { agregarOnda(paso); relojPasos_ = 0.4; }
    }
    for (const EventoRuido& e : jugador->vaciarRuidos()) { bus.publicar(e); agregarOnda(e); }
}

void NivelInfiltracion::actualizarGuardias(double dt) {
    vistoAntes_ = vistoEsteCuadro_;
    vistoEsteCuadro_ = false;
    ruidosCuadro_ = bus.consumirCerca({0.0, 0.0}, 1e9);
    if (!guardiasActivos_) return;

    const bool oculto = esconditeActual_ && jugador->estaEscondido() && esconditeActual_->ocupanteEsSeguro();
    const double mult = 1.0 + 0.15 * nivelAlerta;
    for (Policia* g : guardias_) {
        g->actualizar(dt);                                           // aturdimiento
        ContextoAgente ctx;
        ctx.dt = dt;
        ctx.tiempo = tiempoMundo_;
        ctx.jugador = jugador.get();
        ctx.mapa = &mapa;
        ctx.ruidos = &ruidosCuadro_;
        ctx.iluminado = [this](const Vector2D& p) {
            for (const Candelabro* c : candelabros_) if (c->iluminaA(p)) return true;
            return false;
        };
        ctx.jugadorOculto = oculto;
        ctx.jugadorInvisible = invulnerable_ > 0.0;
        ctx.alarmaActiva = alarmaActiva_;
        ctx.posAlarma = posAlarma_;
        ctx.multVelocidad = mult;
        g->getAgente()->actualizar(ctx);

        sonarCambioDeIcono(*g);
        if (ctx.vioAlJugador) {
            vistoEsteCuadro_ = true;
            ultimaPosVista_ = jugador->getPosicion();
            if (alarmaActiva_) vistoDuranteAlarma_ = true;
        }
        if (ctx.pideAlarma && enfriamientoAlarma_ <= 0.0) dispararAlarma(ctx.vioAlJugador ? jugador->getPosicion() : g->getAgente()->razonamiento.ultimaPosSospechosa);
        if (ctx.capturaPedida) {
            capturar(*g);
            return;                                                  // los guardias se reiniciaron
        }
    }
    if (vistoEsteCuadro_ && !vistoAntes_)
        if (auto* c = dynamic_cast<Cartman*>(jugador.get())) c->alSerVisto();      // ser visto le da rabia
}

void NivelInfiltracion::actualizarReflector() {
    if (!reflector_ || invulnerable_ > 0.0 || jugador->estaEscondido() || !jugador->estaVivo()) return;
    const Vector2D t = torsoDe(*jugador);
    if (reflector_->iluminaA(t) && mapa.lineaDeVision(reflector_->eje(), t)) {
        vistoEsteCuadro_ = true;
        ultimaPosVista_ = jugador->getPosicion();
        if (!alarmaActiva_) {
            if (enfriamientoAlarma_ <= 0.0) { mensaje("¡El reflector te descubrió!", 3.0); dispararAlarma(jugador->getPosicion()); }
        } else {
            vistoDuranteAlarma_ = true;
        }
    }
}

void NivelInfiltracion::dispararAlarma(const Vector2D& pos) {
    if (alarmaActiva_ || enfriamientoAlarma_ > 0.0) return;
    alarmaActiva_ = true;
    alarma.reiniciar(Const::DURACION_ALARMA);
    vistoDuranteAlarma_ = false;
    ++alarmasDisparadas_;
    posAlarma_ = pos;
    if (reflector_) reflector_->iniciarAlarma();
    for (Policia* g : guardias_) g->getAgente()->notificarAlarma(pos);
    mensaje("¡ALARMA! Todos los guardias te buscan durante 30 s. Escóndete o que no te vean.", 4.5);
}

void NivelInfiltracion::actualizarAlarma(double dt) {
    if (!alarmaActiva_) return;
    alarma.actualizar(dt);
    if (alarma.haExpirado()) finalizarAlarma();
}

void NivelInfiltracion::finalizarAlarma() {
    alarmaActiva_ = false;
    enfriamientoAlarma_ = 4.0;
    if (reflector_) reflector_->terminarAlarma();
    if (vistoDuranteAlarma_) {
        ++nivelAlerta;
        mensaje("Te vieron durante la alarma: los guardias están más alerta (rondas más rápidas y un guardia más).", 5.0);
        if (nivelAlerta <= 2) spawnGuardiaExtra();
    } else {
        mensaje("La alarma se apagó: nadie te vio durante 30 s.", 4.0);
    }
}

void NivelInfiltracion::spawnGuardiaExtra() {
    if (rutasGuardias_.empty() || guardias_.size() >= 7) return;
    // refuerzo: usa la ronda de otro guardia empezando por el extremo más lejano al jugador
    std::vector<Vector2D> ruta = rutasGuardias_[static_cast<std::size_t>(nivelAlerta) % rutasGuardias_.size()];
    if (ruta.size() >= 2 && ruta.front().distancia(jugador->getPosicion()) < ruta.back().distancia(jugador->getPosicion()))
        std::reverse(ruta.begin(), ruta.end());
    crearGuardia(ruta, false);
}

void NivelInfiltracion::capturar(Policia& g) {
    if (esconditeActual_ && jugador->estaEscondido()) {              // lo vieron entrar: lo sacan del armario
        esconditeActual_->salir(*jugador);
        esconditeActual_ = nullptr;
    }
    if (!g.capturar()) return;
    sonar(Sonido::CAPTURA);
    const bool derrota = registrarCaptura();
    if (derrota) { terminar(EstadoNivel1::DERROTA_CAPTURAS); return; }
    mensaje("¡Te atraparon! (" + std::to_string(capturas) + "/3) −20 s. Vuelves al último punto seguro.", 4.5);
    reaparecerTrasCaptura();
}

void NivelInfiltracion::reaparecerTrasCaptura() {
    jugador->setEnEscalera(false);
    jugador->agacharse(false);
    jugador->setPosicion(checkpoint_);
    jugador->setVelocidad({0.0, 0.0});
    jugador->caer();
    invulnerable_ = Const::INVULNERABILIDAD_TRAS_CAPTURA;
    for (std::size_t i = 0; i < guardias_.size(); ++i) {
        Policia* g = guardias_[i];
        g->reaparecer(inicioGuardias_[i]);
        g->setPuntoRonda(1);
        g->getAgente()->reiniciarTrasCaptura();                       // la MEMORIA compartida no se borra
        g->getAgente()->ultimoIndiceRonda = g->getIndiceRuta();
    }
    if (alarmaActiva_) {
        alarmaActiva_ = false;
        alarma.reiniciar(Const::DURACION_ALARMA);
        if (reflector_) reflector_->terminarAlarma();
    }
    enfriamientoAlarma_ = 3.0;
    camara.seguir(*jugador);
}

// =============================================================================================
// Final, puntaje y textos
// =============================================================================================
void NivelInfiltracion::terminar(EstadoNivel1 e) {
    estado_ = e;
    if (e == EstadoNivel1::VICTORIA) { marcarCompletado(); calcularPuntaje(); }
}

void NivelInfiltracion::calcularPuntaje() {
    puntaje_ = DesglosePuntaje{};
    puntaje_.base = Const::PUNTOS_BASE;
    puntaje_.tiempo = static_cast<int>(std::max(0.0, reloj.tiempoRestante())) * Const::PUNTOS_POR_SEGUNDO;
    puntaje_.sinAlarma = alarmasDisparadas_ == 0 ? Const::PUNTOS_SIN_ALARMA : 0;
    puntaje_.papas = papasRecogidas_ * Const::PUNTOS_POR_PAPAS;
    puntaje_.bonusPapas = (papasTotales_ > 0 && papasRecogidas_ >= papasTotales_) ? Const::PUNTOS_TODAS_PAPAS : 0;
    puntaje_.total = puntaje_.base + puntaje_.tiempo + puntaje_.sinAlarma + puntaje_.papas + puntaje_.bonusPapas;
}

void NivelInfiltracion::mensaje(const std::string& t, double seg) {
    mensajes_.push_back(MensajeNivel{t, seg});
    while (mensajes_.size() > 3) mensajes_.pop_front();
}

std::string NivelInfiltracion::pista() const {
    const std::string otro = (jugador && jugador->getTipo() == TipoPersonaje::CARTMAN) ? "Butters" : "Cartman";
    if (espadaObtenida) return otro + " (walkie-talkie): ¡Ya la tienes! Corre al portón, a la izquierda del jardín.";
    if (puertaAbierta_ || (jugador && jugador->cantidad(TipoItem::LLAVE) > 0))
        return otro + " (walkie-talkie): La vitrina está al fondo de la sala de la espada. Rómpela con E.";
    return otro + " (walkie-talkie): La llave está en la alcoba, arriba a la derecha. La puerta con llave es la del comedor.";
}

std::string NivelInfiltracion::razonDerrota() const {
    if (estado_ == EstadoNivel1::DERROTA_TIEMPO) return "Se acabó el tiempo: llegó el cambio de guardia.";
    if (estado_ == EstadoNivel1::DERROTA_CAPTURAS) return "Te atraparon tres veces.";
    return "";
}

// =============================================================================================
// Sonido
// =============================================================================================
void NivelInfiltracion::sonarCambioDeIcono(const Policia& g) {
    const IconoAgente ahora = g.getAgente()->icono();
    auto it = iconos_.find(&g);
    const IconoAgente antes = it == iconos_.end() ? IconoAgente::NINGUNO : it->second;
    iconos_[&g] = ahora;
    if (ahora == antes) return;
    if (ahora == IconoAgente::ALERTA && enfriaAlerta_ <= 0.0) {             // «¡!»: lo vio
        sonarEn(Sonido::GUARDIA_ALERTA, g.getPosicion());
        enfriaAlerta_ = 2.0;
        enfriaSospecha_ = std::max(enfriaSospecha_, 1.0);
    } else if (ahora == IconoAgente::SOSPECHA && antes == IconoAgente::NINGUNO && enfriaSospecha_ <= 0.0) {   // «¿?»
        sonarEn(Sonido::GUARDIA_SOSPECHA, g.getPosicion());
        enfriaSospecha_ = 1.5;
    }
}

void NivelInfiltracion::estadoAudio(EstadoAudio& a) const {
    a.musica = alarmaActiva_ ? Musica::ALARMA : Musica::NIVEL1;
    if (estado_ != EstadoNivel1::EN_CURSO) return;                         // terminó: callan los bucles
    if (alarmaActiva_) a.bucle(Bucle::ALARMA) = 1.0;
    const double r = reloj.tiempoRestante();
    if (r <= Const::RELOJ_TIC_S) a.bucle(Bucle::RELOJ) = 0.45 + 0.55 * (1.0 - std::max(0.0, r) / Const::RELOJ_TIC_S);
}

// =============================================================================================
// Dificultad
// =============================================================================================
void NivelInfiltracion::setDificultad(Dificultad d) {
    perfil_ = PerfilDificultad::de(d);
    for (Policia* g : guardias_) perfil_.aplicar(*g->getAgente());
}
