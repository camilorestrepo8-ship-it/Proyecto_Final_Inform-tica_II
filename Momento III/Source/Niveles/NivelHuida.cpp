#include "NivelHuida.h"
#include "../nucleo/Errores.h"
#include <algorithm>
#include <cmath>
#include "../personajes/Butters.h"
#include "../personajes/Cartman.h"

namespace {
constexpr double MARGEN_ITEM = 10.0;
constexpr double TOLDO_ANCHO = 150.0;       // parte de la lona donde se puede caer (toldo_reposo.png)
constexpr double TOLDO_ALTO_LONA = 74.0;    // altura de la lona sobre la calle
constexpr double ANCHO_VISTA = Const::ANCHO_VENTANA;

AccionSoldado accionDesdeTexto(const std::string& t) {
    if (t == "disparar") return AccionSoldado::DISPARAR;
    if (t == "lanzar_gas") return AccionSoldado::LANZAR_GAS;
    return AccionSoldado::AUTOMATICA;
}
}  // namespace

NivelHuida::NivelHuida()
    : Nivel(2, 3600.0, ModoVista::SCROLL_HORIZONTAL, Rectangulo(0, 0, Const::N2_ANCHO, Const::ALTO_VENTANA)) {}

NivelHuida::~NivelHuida() = default;

// =============================================================================================
// Inicialización
// =============================================================================================
bool NivelHuida::inicializar(const std::string& rutaJson, std::unique_ptr<Jugador> j, std::string* error) {
    if (!mapa.cargar(rutaJson, error)) return false;
    controlador_.setMapa(&mapa);
    jugador = std::move(j);

    enemigos.clear(); objetos.clear(); proyectiles.clear();
    toldos_.clear(); barricadas_.clear(); items_.clear(); cajas_.clear(); mensajes_.clear();
    tramos.clear(); tramosPendientes_.clear(); apariciones_.clear(); capas.clear();
    comandante = nullptr; toldoContacto_ = nullptr;
    estado_ = EstadoNivel2::EN_CURSO;
    tiempoMundo_ = 0.0; distanciaRecorrida = 0.0; tramosDescartados_ = 0; tOrden_ = -100.0; explosiones_.clear();
    frenteSoldados = Const::N2_FRENTE_INICIAL; velFrente_ = Const::N2_FRENTE_VEL_INICIAL;
    impactos_ = 0; vecesSoltoEspada_ = 0; invulnerable_ = 0.0; tempSeguro_ = 0.0;
    papasRecogidas_ = 0; papasTotales_ = 0;
    peleaIniciada_ = false; inicioPelea_ = 0.0; finPelea_ = -1.0; comandanteInv_ = 0.0; dirPatrulla_ = -1.0;
    avisoMeta_ = avisoPisoton_ = avisoBarricada_ = avisoGas_ = 0.0;
    avisoParaguasDado_ = avisoToldoDado_ = false;
    puntaje_ = DesglosePuntaje2{};
    reloj.reiniciar(3600.0);                       // el Nivel 2 no tiene límite: el reloj solo mide (récord ≤ 60 s)
    completado_ = false;

    const Json& d = mapa.datos();
    camara = Camara(ModoVista::SCROLL_HORIZONTAL, Rectangulo(0, 0, mapa.anchoPx(), mapa.altoPx()));
    try {                                          // un toldo con k = 0 en el JSON, por ejemplo, lanza ErrorParametro
        cargarTramos(d);
        crearObjetos(d);
    } catch (const ErrorJuego& e) {
        if (error) *error = std::string("Nivel 2 (") + rutaJson.substr(rutaJson.find_last_of("/\\") + 1) + "): " + e.what();
        return false;
    }

    // capas de fondo (de atrás hacia adelante)
    const Json& px = d["parallax"];
    capas.push_back(CapaParallax{"capa0_cielo", px["capa0_cielo"].num(0.1), 0.0});
    capas.push_back(CapaParallax{"capa1_montanas", px["capa1_montanas"].num(0.25), 0.0});
    capas.push_back(CapaParallax{"capa2_ciudad_lejana", px["capa2_ciudad_lejana"].num(0.5), 0.0});

    // el jugador llega del Nivel 1 con la espada
    const Vector2D spawn(Const::N2_SPAWN_X, d["calle_y"].num(Const::N2_CALLE_Y));
    if (!jugador->tieneEspada()) jugador->agregarItem(TipoItem::ESPADA);
    if (jugador->getTipo() == TipoPersonaje::BUTTERS && jugador->cantidad(TipoItem::CAPA_ALUMINIO) == 0)
        jugador->agregarItem(TipoItem::CAPA_ALUMINIO);           // (*) Butters guardó su capa de aluminio
    jugador->setPosicion(spawn);
    jugador->setVelocidad({0.0, 0.0});
    jugador->aterrizar(spawn.y);
    puntoSeguro_ = spawn;
    yMinAire_ = spawn.y;
    camara.seguir(*jugador);
    actualizarTramos();
    sonidos_.clear();
    sonidosJugador_.reiniciar(*jugador);
    mensaje("¡Corre! Los soldados vienen detrás. Llega al carro de escape con la espada.", 5.0);
    return true;
}

void NivelHuida::cargarTramos(const Json& d) {
    const Json& ts = d["tramos"];
    const Json& os = d["objetos"];
    apariciones_.assign(std::max<std::size_t>(1, ts.tam()), {});
    for (std::size_t i = 0; i < ts.tam(); ++i) {
        const Json& e = ts[i];
        Tramo t;
        t.plantilla = e["indice"].entero(static_cast<int>(i));
        t.inicioX = e["x"].num(1280.0 * i);
        t.ancho = e["w"].num(1280.0);
        t.archivo = e["archivo"].texto();
        t.nombre = e["nombre"].texto();
        const Json& r = e["colisiones"];
        const int desde = r[0].entero(0), hasta = r[1].entero(0);
        const auto& cs = mapa.getColisiones();
        for (int k = desde; k < hasta && k < static_cast<int>(cs.size()); ++k) t.colisiones.push_back(cs[k]);
        // objetos que caen dentro de este tramo
        for (std::size_t k = 0; k < os.tam(); ++k) {
            const Json& o = os[k];
            const double x = o["x"].num();
            if (x < t.inicioX || x >= t.inicioX + t.ancho) continue;
            const std::string tipo = o["tipo"].texto();
            if (tipo == "toldo") ++t.numToldos;
            if (tipo == "soldado" || tipo == "comandante") {
                ++t.numSoldados;
                AparicionEnemigo a;
                a.esComandante = tipo == "comandante";
                a.pos = Vector2D(x, o["y"].num(Const::N2_CALLE_Y));
                a.accion = accionDesdeTexto(o["accion"].texto());
                if (t.plantilla >= 0 && t.plantilla < static_cast<int>(apariciones_.size()))
                    apariciones_[t.plantilla].push_back(a);
            }
        }
        tramosPendientes_.push_back(t);
    }
    std::sort(tramosPendientes_.begin(), tramosPendientes_.end(),
              [](const Tramo& a, const Tramo& b) { return a.inicioX < b.inicioX; });
}

void NivelHuida::crearObjetos(const Json& d) {
    const Json& os = d["objetos"];
    const double calle = d["calle_y"].num(Const::N2_CALLE_Y);
    int nBarricadas = 0;
    for (std::size_t i = 0; i < os.tam(); ++i) {
        const Json& o = os[i];
        const std::string t = o["tipo"].texto();
        const Vector2D p(o["x"].num(), o["y"].num(calle));
        if (t == "toldo") {
            // El JSON trae k y b de referencia (1800, 40); se escalan al modelo del juego (326, 3) para que el rebote
            // sea el del diseño: solo ≈ 100 px, saltando a tiempo ≈ 300 px.
            const double k = o["k"].num(Const::TOLDO_K_JSON_REF) * (Const::TOLDO_K_JUEGO / Const::TOLDO_K_JSON_REF);
            const double b = o["b"].num(Const::TOLDO_B_JSON_REF) * (Const::TOLDO_B_JUEGO / Const::TOLDO_B_JSON_REF);
            const Rectangulo sup(p.x - TOLDO_ANCHO / 2.0, p.y - TOLDO_ALTO_LONA, TOLDO_ANCHO, 12.0);
            auto toldo = std::make_unique<Toldo>(sup, k, b);
            toldos_.push_back(toldo.get());
            objetos.push_back(std::move(toldo));
            Colision c;                                          // la lona se pisa como una plataforma
            c.caja = sup; c.tipo = TipoTile::PLATAFORMA; c.etiqueta = "toldo"; c.bloqueaGuardias = false;
            mapa.agregarColision(c);
        } else if (t == "barricada") {
            const std::string etq = "barricada_" + std::to_string(++nBarricadas);
            auto b = std::make_unique<Barricada>(p, etq);
            Colision c;
            c.caja = b->getCaja(); c.tipo = TipoTile::SOLIDO; c.etiqueta = etq;
            mapa.agregarColision(c);
            barricadas_.push_back(b.get());
            objetos.push_back(std::move(b));
        } else if (t == "caja") {                                // caja suelta: un escalón sólido de 80×80
            Colision c;
            c.caja = Rectangulo(p.x - 40.0, p.y - 80.0, 80.0, 80.0); c.tipo = TipoTile::SOLIDO; c.etiqueta = "caja";
            mapa.agregarColision(c);
            cajas_.push_back(p);
        } else if (t == "pasabocas" || t == "paraguas") {
            auto it = std::make_unique<Item>(t == "pasabocas" ? TipoItem::PASABOCAS : TipoItem::PARAGUAS, p);
            if (t == "pasabocas") ++papasTotales_;
            items_.push_back(it.get());
            objetos.push_back(std::move(it));
        } else if (t == "carro_escape") {
            posCarro_ = p;
        } else if (t == "meta") {
            posBandera_ = p;
        }
    }
    zonaMeta_ = Rectangulo(posCarro_.x - 130.0, calle - 130.0, 260.0, 130.0);
    const Json& zs = d["zonas"];
    for (std::size_t i = 0; i < zs.tam(); ++i)
        if (zs[i]["nombre"].texto() == "meta_carro")
            zonaMeta_ = Rectangulo(zs[i]["x"].num(), zs[i]["y"].num(), zs[i]["w"].num(), zs[i]["h"].num());
    distanciaMeta = std::max(1.0, zonaMeta_.x - Const::N2_SPAWN_X);
}

// =============================================================================================
// Cola de tramos: entran por la derecha antes de verse y salen por la izquierda cuando ya quedaron atrás
// =============================================================================================
void NivelHuida::actualizarTramos() {
    const double izq = camara.getPosicion().x;
    const double der = izq + ANCHO_VISTA;
    while (!tramosPendientes_.empty() && tramosPendientes_.front().inicioX < der + 320.0) {
        activarTramo(tramosPendientes_.front());
        tramos.push_back(tramosPendientes_.front());
        tramosPendientes_.pop_front();
    }
    while (tramos.size() > 1 && tramos.front().inicioX + tramos.front().ancho < izq - 320.0) {
        tramos.pop_front();
        ++tramosDescartados_;
    }
}

void NivelHuida::activarTramo(const Tramo& t) {
    if (t.plantilla < 0 || t.plantilla >= static_cast<int>(apariciones_.size())) return;
    for (const AparicionEnemigo& a : apariciones_[t.plantilla]) {
        if (a.esComandante) {
            auto c = std::make_unique<Comandante>(a.pos);
            c->setObjetivo(jugador.get());
            c->setSueloY(a.pos.y);
            c->setMirandoDerecha(false);
            comandante = c.get();
            enemigos.push_back(std::move(c));
        } else {
            const double cad = a.accion == AccionSoldado::LANZAR_GAS ? Const::N2_CADENCIA_GAS : Const::N2_CADENCIA_BALA;
            auto s = std::make_unique<Soldado>(a.pos, cad);
            s->setAccion(a.accion);
            s->setObjetivo(jugador.get());
            s->setSueloY(a.pos.y);
            s->setMirandoDerecha(false);
            s->reiniciarRecarga();                              // no dispara apenas aparece
            enemigos.push_back(std::move(s));
        }
    }
}

const Tramo* NivelHuida::tramoActual() const {
    if (!jugador) return nullptr;
    const double x = jugador->getPosicion().x;
    for (const Tramo& t : tramos)
        if (x >= t.inicioX && x < t.inicioX + t.ancho) return &t;
    return tramos.empty() ? nullptr : &tramos.back();
}

// =============================================================================================
// Cuadro de juego
// =============================================================================================
void NivelHuida::actualizar(double dt, const EntradaJugador& in) {
    for (auto& m : mensajes_) m.restante -= dt;
    while (!mensajes_.empty() && mensajes_.front().restante <= 0.0) mensajes_.pop_front();
    if (estado_ != EstadoNivel2::EN_CURSO || !jugador) return;

    observarJugador();                                                // pasos, saltos, paraguas… del cuadro anterior
    tiempoMundo_ += dt;
    reloj.actualizar(dt);
    invulnerable_ = std::max(0.0, invulnerable_ - dt);
    comandanteInv_ = std::max(0.0, comandanteInv_ - dt);
    for (double* a : {&avisoMeta_, &avisoPisoton_, &avisoBarricada_, &avisoGas_}) *a = std::max(0.0, *a - dt);
    for (Explosion& x : explosiones_) x.edad += dt;
    explosiones_.erase(std::remove_if(explosiones_.begin(), explosiones_.end(), [](const Explosion& x) { return x.edad > 0.6; }),
                       explosiones_.end());
    for (Toldo* t : toldos_) if (t != toldoContacto_) t->actualizar(dt);      // anima los toldos que no se usan

    // 1. jugador (entrada, físicas, toldos, barricadas, objetos)
    actualizarJugador(in, dt);
    actualizarBarricadas(dt);
    recogerItems();
    revisarAguaYCaidas();

    // 2. cámara, cola de tramos y parallax
    camara.seguir(*jugador);
    actualizarTramos();
    for (CapaParallax& c : capas) c.desplazamiento = camara.getPosicion().x * c.factor;
    distanciaRecorrida = std::max(distanciaRecorrida, jugador->getPosicion().x - Const::N2_SPAWN_X);

    // 3. enemigos, proyectiles y frente de soldados
    actualizarEnemigos(dt);
    actualizarComandante(dt);
    contactoConEnemigos();
    actualizarProyectiles(dt);
    actualizarFrente(dt);
    if (estado_ != EstadoNivel2::EN_CURSO) return;

    // 4. punto seguro y meta
    actualizarPuntoSeguro(dt);
    revisarMeta();
    bus.limpiar();
}

// =============================================================================================
// Jugador
// =============================================================================================
void NivelHuida::actualizarJugador(const EntradaJugador& in, double dt) {
    Jugador& j = *jugador;
    if (in.habilidad) usarHabilidad();
    if (in.interactuar) interactuar();

    // Butters se pone nervioso con los soldados cerca (temblor); en el Nivel 2 solo se ve en la animación.
    if (auto* b = dynamic_cast<Butters*>(&j)) {
        double dmin = 1e9;
        for (const auto& e : enemigos)
            if (e->estaVivo()) dmin = std::min(dmin, e->getPosicion().distancia(j.getPosicion()));
        dmin = std::min(dmin, std::max(0.0, j.getPosicion().x - frenteSoldados));
        b->ponerseNervioso(dmin);
    }

    // paraguas: se abre manteniendo «arriba» en el aire (si lo tiene y no está junto a una escalera)
    const Vector2D p0 = j.getPosicion();
    if (in.arriba && !j.estaEnSuelo() && !j.estaEnEscalera() && !mapa.escaleraEn(p0.x, p0.y, 8.0)) {
        if (j.cantidad(TipoItem::PARAGUAS) > 0) j.abrirParaguas();
    } else if (!in.arriba) {
        j.cerrarParaguas();
    }

    if (toldoContacto_ && toldoContacto_->sostieneA(j)) {
        actualizarToldoContacto(in, dt);
    } else {
        toldoContacto_ = nullptr;
        const int aterrizajesAntes = j.aterrizajes();
        controlador_.avanzar(j, in, dt);
        if (j.aterrizajes() != aterrizajesAntes) {                   // acaba de tocar piso viniendo del aire
            if (Toldo* t = toldoBajo(j)) {
                const double v = j.velocidadUltimoAterrizaje();
                if (v >= Const::TOLDO_VEL_MIN_REBOTE) {
                    t->impulsar(j, v);
                    toldoContacto_ = t;
                    if (!avisoToldoDado_) {
                        mensaje("¡Un toldo! Salta justo cuando la lona esté más hundida para salir más alto.", 4.0);
                        avisoToldoDado_ = true;
                    }
                }
            }
        }
    }

    // no puede devolverse más allá del borde izquierdo de la pantalla
    Vector2D p = j.getPosicion();
    const double minX = camara.getPosicion().x + Const::N2_VENTANA_ATRAS + j.getAncho() / 2.0;
    if (p.x < minX) {
        p.x = minX;
        j.setPosicion(p);
        Vector2D v = j.getVelocidad();
        if (v.x < 0.0) { v.x = 0.0; j.setVelocidad(v); }
    }
    // altura alcanzada en este salto (para el pisotón al Comandante)
    if (j.estaEnSuelo() || j.estaEnEscalera()) yMinAire_ = j.getPosicion().y;
    else yMinAire_ = std::min(yMinAire_, j.getPosicion().y);
}

void NivelHuida::actualizarToldoContacto(const EntradaJugador& in, double dt) {
    Jugador& j = *jugador;
    Toldo* t = toldoContacto_;
    if (in.saltar) t->registrarSalto();                     // salto a tiempo: más hundido = más alto
    j.correr(in.correr);
    j.mover(Vector2D(in.ejeX, 0.0), dt);                     // camina sobre la lona (solo x: el toldo maneja y)
    j.actualizar(dt);
    t->actualizar(dt);
    controlador_.resolverColisiones(j);

    if (t->hayContacto()) {
        // se bajó caminando por un lado
        const Rectangulo& s = t->getSuperficie();
        const double x = j.getPosicion().x, hw = j.getAncho() / 2.0 - 4.0;
        if (x + hw < s.x || x - hw > s.derecha()) { t->soltar(); j.caer(); toldoContacto_ = nullptr; }
    } else {
        toldoContacto_ = nullptr;                             // el toldo lo lanzó hacia arriba
        Vector2D v = j.getVelocidad();
        sonar(Sonido::TOLDO_REBOTE, std::clamp(-v.y / 750.0, 0.45, 1.0));
        if (v.y < -Const::TOLDO_VEL_SALIDA_MAX) { v.y = -Const::TOLDO_VEL_SALIDA_MAX; j.setVelocidad(v); }
    }
}

Toldo* NivelHuida::toldoBajo(const Jugador& j) {
    const Vector2D p = j.getPosicion();
    const double hw = j.getAncho() / 2.0 - 4.0;
    for (Toldo* t : toldos_) {
        const Rectangulo& s = t->getSuperficie();
        if (std::fabs(p.y - s.y) < 1.0 && p.x + hw > s.x && p.x - hw < s.derecha()) return t;
    }
    return nullptr;
}

void NivelHuida::teletransportarJugador(const Vector2D& pies) {
    if (toldoContacto_) { toldoContacto_->soltar(); toldoContacto_ = nullptr; }
    jugador->setEnEscalera(false);
    controlador_.olvidarEscalera();
    jugador->setPosicion(pies);
    jugador->setVelocidad({0.0, 0.0});
    jugador->caer();
    yMinAire_ = pies.y;
    camara.seguir(*jugador);
}

double NivelHuida::alturaMaximaDelSalto() const {
    return std::max(0.0, Const::N2_CALLE_Y - yMinAire_);
}

void NivelHuida::usarHabilidad() {
    Jugador& j = *jugador;
    if (auto* c = dynamic_cast<Cartman*>(&j)) {
        if (j.cantidad(TipoItem::PASABOCAS) > 0) {
            c->usarHabilidad();
            mensaje("¡Cartman se comió las papas: fortachón 10 s! Ahora puede derribar barricadas.");
        } else {
            mensaje("No tienes papas para comer.");
        }
    } else if (auto* b = dynamic_cast<Butters*>(&j)) {
        if (j.cantidad(TipoItem::CAPA_ALUMINIO) > 0) {
            b->usarHabilidad();
            std::vector<Enemigo*> es;
            for (const auto& e : enemigos) es.push_back(e.get());
            const int n = b->gritoAlterEgo(es);
            mensaje(n > 0 ? "¡Profesor Caos! Su grito dejó quietos a " + std::to_string(n) + " soldado(s)." : "¡Profesor Caos!");
        } else {
            mensaje("Ya usaste la capa de aluminio.");
        }
    }
}

void NivelHuida::interactuar() {
    const Jugador& j = *jugador;
    for (Barricada* b : barricadas_) {
        if (b->estaDerribada()) continue;
        const Vector2D bp = b->getPosicion(), p = j.getPosicion();
        if (std::fabs(bp.x - p.x) > b->getAncho() / 2.0 + 60.0 || std::fabs(bp.y - p.y) > 60.0) continue;
        if (b->derribar(j)) {
            mapa.setActiva(b->getEtiqueta(), false);
            sonar(Sonido::BARRICADA);
            mensaje("¡PUM! Cartman fortachón derribó la barricada.");
        } else {
            mensaje("Sáltala… o come papas (Q) con Cartman para derribarla.");
        }
        return;
    }
}

void NivelHuida::actualizarBarricadas(double dt) {
    const Jugador& j = *jugador;
    for (Barricada* b : barricadas_) {
        b->actualizar(dt);
        if (b->estaDerribada()) continue;
        // Cartman fortachón la tumba con solo empujarla
        Rectangulo c = j.getCaja();
        c.x -= 6.0; c.ancho += 12.0;
        if (Barricada::puedeDerribar(j) && c.intersecta(b->getCaja()) && b->derribar(j)) {
            mapa.setActiva(b->getEtiqueta(), false);
            sonar(Sonido::BARRICADA);
            mensaje("¡PUM! Cartman fortachón derribó la barricada.");
        } else if (c.intersecta(b->getCaja()) && j.estaEnSuelo() && avisoBarricada_ <= 0.0) {
            mensaje(j.getTipo() == TipoPersonaje::CARTMAN ? "Barricada: sáltala o come papas (Q) para derribarla."
                                                           : "Barricada: ¡sáltala!");
            avisoBarricada_ = 6.0;
        }
    }
}

void NivelHuida::recogerItems() {
    Jugador& j = *jugador;
    Rectangulo c = j.getCaja();
    c.x -= MARGEN_ITEM; c.y -= MARGEN_ITEM; c.ancho += 2 * MARGEN_ITEM; c.alto += 2 * MARGEN_ITEM;
    for (Item* it : items_) {
        if (!it->estaActivo() || !c.intersecta(it->getCaja())) continue;
        it->alInteractuar(j);
        sonar(Sonido::RECOGER);
        switch (it->getTipoItem()) {
            case TipoItem::PASABOCAS:
                ++papasRecogidas_;
                mensaje(j.getTipo() == TipoPersonaje::CARTMAN ? "Papas: +150. Cómelas con Q para volverte fortachón."
                                                               : "Papas: +150 puntos.");
                break;
            case TipoItem::PARAGUAS:
                if (!avisoParaguasDado_) mensaje("¡Un paraguas! Mantén W (o ↑) en el aire para caer despacio.", 4.5);
                avisoParaguasDado_ = true;
                break;
            case TipoItem::ESPADA:
                mensaje("¡Recuperaste la espada! Al carro, rápido.");
                break;
            default: break;
        }
    }
}

// =============================================================================================
// Soldados y Comandante
// =============================================================================================
std::vector<const Soldado*> NivelHuida::soldados() const {
    std::vector<const Soldado*> r;
    for (const auto& e : enemigos)
        if (e.get() != comandante && e->estaActivo())
            if (const auto* s = dynamic_cast<const Soldado*>(e.get())) r.push_back(s);
    return r;
}

void NivelHuida::actualizarEnemigos(double dt) {
    const Vector2D pj = jugador->getPosicion();
    const double izq = camara.getPosicion().x, der = izq + ANCHO_VISTA;
    for (auto& e : enemigos) {
        if (e.get() == comandante) continue;
        auto* s = static_cast<Soldado*>(e.get());
        if (!s->estaActivo()) continue;
        s->actualizar(dt);
        // se quedó atrás: se une al frente
        if (s->getPosicion().x < std::min(frenteSoldados, izq - 300.0)) { s->desactivar(); continue; }
        if (!s->estaVivo() || s->estaAturdido()) continue;
        const double dx = pj.x - s->getPosicion().x;
        s->setMirandoDerecha(dx >= 0.0);
        const bool enPantalla = s->getPosicion().x > izq - 20.0 && s->getPosicion().x < der + 20.0;
        if (!enemigosActivos_ || !enPantalla || !s->puedeDisparar()) continue;
        std::unique_ptr<Proyectil> pr;
        if (s->getAccion() == AccionSoldado::LANZAR_GAS) {
            if (std::fabs(dx) <= Const::N2_ALCANCE_GAS && std::fabs(dx) >= 90.0) pr = s->atacar();
        } else if (std::fabs(dx) <= Soldado::ALCANCE_BALA) {
            pr = s->atacar();
        }
        if (pr) {
            // bala de goma: disparo · lata de gas: se oye el lanzamiento (luego su mecha y la nube)
            if (dynamic_cast<ProyectilParabolico*>(pr.get())) sonarEn(Sonido::LANZAR, s->getPosicion(), 0.6);
            else sonarEn(Sonido::DISPARO, s->getPosicion());
            proyectiles.push_back(std::move(pr));
        }
    }
}

void NivelHuida::actualizarComandante(double dt) {
    if (!comandante) return;
    Comandante& c = *comandante;
    c.actualizar(dt);
    if (!c.estaVivo()) return;
    const Vector2D pj = jugador->getPosicion();

    if (!peleaIniciada_ && pj.x >= Const::N2_ARENA_X) {
        peleaIniciada_ = true;
        inicioPelea_ = tiempoMundo_;
        sonarEn(Sonido::COMANDANTE_ORDENA, c.getPosicion());
        mensaje("¡El Comandante! Cáele encima 3 veces desde lo alto: rebota en los toldos o salta desde el tejado.", 6.0);
    }
    if (!peleaIniciada_ || c.estaAturdido()) return;

    // patrulla lenta frente al carro
    Vector2D p = c.getPosicion();
    p.x += dirPatrulla_ * Const::N2_COMANDANTE_VEL * dt;
    if (p.x < Const::N2_COMANDANTE_PATRULLA_MIN) { p.x = Const::N2_COMANDANTE_PATRULLA_MIN; dirPatrulla_ = 1.0; }
    if (p.x > Const::N2_COMANDANTE_PATRULLA_MAX) { p.x = Const::N2_COMANDANTE_PATRULLA_MAX; dirPatrulla_ = -1.0; }
    c.setPosicion(p);
    c.setMirandoDerecha(pj.x >= p.x);
    if (!enemigosActivos_) return;

    if (std::fabs(pj.x - p.x) <= Const::N2_COMANDANTE_ACTIVA)
        if (auto g = c.atacar()) { sonarEn(Sonido::LANZAR, p, 0.8); proyectiles.push_back(std::move(g)); }
    auto refuerzos = c.llamarRefuerzos();
    if (!refuerzos.empty()) sonarEn(Sonido::COMANDANTE_ORDENA, p);
    for (auto& r : refuerzos) {                                 // fase 2 y 3: dos soldados más
        r->setAccion(AccionSoldado::DISPARAR);
        r->setLatasGas(0);
        r->setCadencia(Const::N2_CADENCIA_BALA);
        Vector2D rp = r->getPosicion();
        rp.x = std::max(rp.x, Const::N2_ARENA_X + 60.0);
        r->setPosicion(rp);
        enemigos.push_back(std::move(r));
        tOrden_ = tiempoMundo_;
        mensaje("¡El Comandante llamó refuerzos!", 3.0);
    }
}

void NivelHuida::contactoConEnemigos() {
    Jugador& j = *jugador;
    const Rectangulo cj = j.getCaja();
    const bool cayendo = !j.estaEnSuelo() && j.getVelocidad().y > 0.0;
    for (auto& e : enemigos) {
        if (!e->estaActivo() || !e->estaVivo() || !cj.intersecta(e->getCaja())) continue;
        const bool desdeArriba = cayendo && j.getPosicion().y <= e->getCaja().y + 24.0;
        if (e.get() == comandante) {
            if (desdeArriba) {
                Vector2D v = j.getVelocidad();
                if (comandanteInv_ > 0.0) {
                    v.y = -300.0;
                } else if (alturaMaximaDelSalto() >= Const::PISOTON_ALTURA_MIN) {
                    comandante->recibirDanio(1);
                    comandanteInv_ = Const::COMANDANTE_INVULNERABLE_S;
                    sonar(Sonido::PISOTON);
                    if (!comandante->estaVivo()) sonar(Sonido::COMANDANTE_VENCIDO);
                    v.y = -Const::PISOTON_REBOTE_VEL;
                    if (!comandante->estaVivo()) {
                        finPelea_ = tiempoMundo_;
                        mensaje("¡Derrotaste al Comandante! Ahora sí: al carro.", 5.0);
                        for (auto& o : enemigos) if (o.get() != comandante) o->aturdir(4.0);
                    } else {
                        mensaje("¡Pisotón! El Comandante pasa a la fase " + std::to_string(comandante->getFase()) + ".");
                    }
                } else {
                    v.y = -300.0;
                    sonar(Sonido::PISOTON, 0.35);                       // rebota sin hacerle daño
                    if (avisoPisoton_ <= 0.0) {
                        mensaje("Desde tan bajito no le haces nada: cáele desde más alto (toldos o tejado).");
                        avisoPisoton_ = 5.0;
                    }
                }
                j.setVelocidad(v);
                j.caer();
                yMinAire_ = j.getPosicion().y;
            } else if (comandanteInv_ <= 0.0 && enemigosActivos_) {
                recibirImpacto("¡El Comandante te empujó!");
                Vector2D v = j.getVelocidad();
                v.x = j.getPosicion().x < e->getPosicion().x ? -320.0 : 320.0;
                v.y = -260.0;
                j.setVelocidad(v);
                j.caer();
            }
            continue;
        }
        if (e->estaAturdido()) continue;                               // un soldado aturdido no estorba
        if (desdeArriba) {                                             // cae sobre un soldado: lo deja noqueado
            e->recibirDanio(e->getVida());
            sonar(Sonido::PISOTON);
            Vector2D v = j.getVelocidad();
            v.y = -420.0;
            j.setVelocidad(v);
            j.caer();
            mensaje("¡Lo aplastaste! Un soldado menos.", 2.5);
        } else if (invulnerable_ <= 0.0 && enemigosActivos_) {
            recibirImpacto("¡Te tumbó un soldado!");
            Vector2D v = j.getVelocidad();
            v.x = j.getPosicion().x < e->getPosicion().x ? -300.0 : 300.0;
            v.y = -240.0;
            j.setVelocidad(v);
            j.caer();
        }
    }
}

// =============================================================================================
// Balas, latas de gas y granadas
// =============================================================================================
void NivelHuida::actualizarProyectiles(double dt) {
    Jugador& j = *jugador;
    const double izq = camara.getPosicion().x, der = izq + ANCHO_VISTA;
    for (auto it = proyectiles.begin(); it != proyectiles.end();) {
        Proyectil* pr = it->get();
        if (!pr->estaActivo()) { it = proyectiles.erase(it); continue; }

        if (auto* pp = dynamic_cast<ProyectilParabolico*>(pr)) {
            const Vector2D pos = pp->getPosicion();
            const Soporte s = mapa.soporteBajoPies(pos.x - 6, pos.x + 6, pos.y, 2.0);
            pp->fijarSuelo(s.hay ? s.y : mapa.altoPx() + 800.0);
            pp->actualizar(dt);
            if (!pp->haExplotado()) {
                if (const Colision* r = mapa.chocaSolido(pp->getCaja())) {     // rebota en muros y techos
                    const Rectangulo c = pp->getCaja();
                    const double ox = std::min(c.derecha(), r->caja.derecha()) - std::max(c.x, r->caja.x);
                    const double oy = std::min(c.abajo(), r->caja.abajo()) - std::max(c.y, r->caja.y);
                    if (ox < oy) pp->colisionarPared(c.centro().x < r->caja.centro().x ? r->caja.x - c.ancho / 2.0 - 0.5
                                                                                       : r->caja.derecha() + c.ancho / 2.0 + 0.5);
                    else if (c.centro().y > r->caja.centro().y) pp->colisionarTecho(r->caja.abajo() + c.alto + 0.5);
                    else pp->fijarSuelo(r->caja.y);
                }
                if (pp->hayImpactoNuevo()) {                                     // la lata o la granada rebota
                    const EventoRuido e = pp->generarRuido();
                    if (e.intensidad > 0.56) sonarEn(Sonido::LATA_REBOTE, pp->getPosicion(), std::clamp(e.intensidad - 0.35, 0.3, 1.0));
                }
            }
            if (pp->explosionNueva() && pp->getTipoParabolico() == TipoProyectil::GRANADA) {
                explosiones_.push_back(Explosion{pp->getPosicion(), 0.0});
                sonarEn(Sonido::EXPLOSION, pp->getPosicion());
                const Vector2D torso(j.getPosicion().x, j.getPosicion().y - j.getAlto() / 2.0);
                if (torso.distancia(pp->getPosicion()) <= pp->getRadioEfecto() && invulnerable_ <= 0.0) {
                    j.aturdir(Const::GRANADA_ATURDIMIENTO);
                    recibirImpacto("¡BOOM! Te alcanzó una granada.");
                }
            }
            if (pp->getTipoParabolico() == TipoProyectil::LATA_GAS && pp->haExplotado()) {
                const bool antes = j.estaConGas();
                pp->aplicarEfecto(j);                                   // dentro de la nube: lento y visión borrosa 3 s
                if (!antes && j.estaConGas() && avisoGas_ <= 0.0) { mensaje("¡Gas! Vas más lento y ves borroso."); avisoGas_ = 5.0; }
            }
            const bool fuera = pp->getPosicion().y > mapa.altoPx() + 200.0 || pp->getPosicion().x < izq - 400.0;
            if (fuera) { it = proyectiles.erase(it); continue; }
        } else {                                                        // bala de goma: línea recta
            pr->actualizar(dt);
            if (mapa.chocaSolido(pr->getCaja())) pr->desactivar();
            else if (pr->getCaja().intersecta(j.getCaja())) {
                pr->desactivar();
                if (invulnerable_ <= 0.0) recibirImpacto("¡Bala de goma!");
            }
            if (pr->getPosicion().x < izq - 200.0 || pr->getPosicion().x > der + 200.0) pr->desactivar();
        }
        if (!pr->estaActivo()) { it = proyectiles.erase(it); continue; }
        ++it;
    }
}

// =============================================================================================
// Frente de soldados, punto seguro, agua y meta
// =============================================================================================
void NivelHuida::actualizarFrente(double dt) {
    if (!frenteActivo_) return;
    velFrente_ = std::min(Const::N2_FRENTE_VEL_MAX, velFrente_ + Const::N2_FRENTE_ACELERACION * dt);
    frenteSoldados += velFrente_ * dt;
    // nunca se queda demasiado atrás de la pantalla (siempre hay presión) …
    frenteSoldados = std::max(frenteSoldados, camara.getPosicion().x - Const::N2_FRENTE_RETRASO_MAX);
    // … y no entra a la plazoleta del Comandante: él quiere atraparte personalmente
    if (peleaIniciada_) frenteSoldados = std::min(frenteSoldados, Const::N2_ARENA_X - 280.0);
    if (distanciaAlFrente() < Const::N2_FRENTE_CONTACTO) terminar(EstadoNivel2::DERROTA_FRENTE);
}

double NivelHuida::distanciaAlFrente() const {
    return jugador ? jugador->getPosicion().x - jugador->getAncho() / 2.0 - frenteSoldados : 1e9;
}

double NivelHuida::progreso() const { return std::clamp(distanciaRecorrida / distanciaMeta, 0.0, 1.0); }

void NivelHuida::actualizarPuntoSeguro(double dt) {
    const Jugador& j = *jugador;
    const Vector2D p = j.getPosicion();
    const double hw = j.getAncho() / 2.0 - 4.0;
    const bool firme = j.estaEnSuelo() && !toldoContacto_ && !toldoBajo(j) && invulnerable_ <= 0.0 && !j.estaEnEscalera();
    if (!firme) { tempSeguro_ = 0.0; return; }
    const Soporte s = mapa.soporteBajoPies(p.x - hw, p.x + hw, p.y, 1.0);
    // lejos del agua: que al reaparecer no se caiga de nuevo
    const bool aguaCerca = mapa.aguaEn(Rectangulo(p.x - 140.0, p.y - 10.0, 280.0, 200.0)) != nullptr;
    if (!s.hay || aguaCerca || !pisoFirmeEn(p.x, s.y)) return;
    // ni junto a un soldado (al reaparecer no debe recibir otro golpe enseguida)
    for (const auto& e : enemigos)
        if (e->estaActivo() && e->estaVivo() && !e->estaAturdido() && e->getPosicion().distancia(p) < 140.0) { tempSeguro_ = 0.0; return; }
    tempSeguro_ += dt;
    if (tempSeguro_ >= Const::N2_SEGURO_CADA_S) { puntoSeguro_ = p; tempSeguro_ = 0.0; }
}

void NivelHuida::revisarAguaYCaidas() {
    const Jugador& j = *jugador;
    if (mapa.aguaEn(j.getCaja()) || j.getPosicion().y > mapa.altoPx() + 60.0) {
        sonar(mapa.aguaEn(j.getCaja()) ? Sonido::SPLASH : Sonido::GOLPE_JUGADOR);
        recibirImpacto("¡Splash! Caíste al agua.", /*porCaida=*/true);
    }
}

void NivelHuida::revisarMeta() {
    if (!jugador->getCaja().intersecta(zonaMeta_)) return;
    if (jugador->tieneEspada()) { terminar(EstadoNivel2::VICTORIA); return; }
    if (avisoMeta_ <= 0.0) { mensaje("¡Sin la espada no nos vamos! Vuelve por ella."); avisoMeta_ = 5.0; }
}

// =============================================================================================
// Impactos: al tercero se suelta la espada y se vuelve al último punto seguro
// =============================================================================================
void NivelHuida::recibirImpacto(const std::string& causa, bool porCaida) {
    if (invulnerable_ > 0.0 && !porCaida) return;
    Jugador& j = *jugador;
    if (!porCaida) sonar(Sonido::GOLPE_JUGADOR);                     // la caída ya sonó (splash o golpe)
    ++impactos_;
    if (auto* c = dynamic_cast<Cartman*>(&j)) c->acumularRabia(Const::RABIA_POR_GOLPE);   // los golpes enfurecen a Cartman
    invulnerable_ = Const::N2_INVULNERABILIDAD;
    if (impactos_ >= 3) {
        const Vector2D destino = puntoDeReaparicion();
        soltarEspada(destino);
        impactos_ = 0;
        volverAPuntoSeguro();
        invulnerable_ = Const::N2_INVULNERABLE_TRAS_PERDER_ESPADA;
        return;
    }
    if (porCaida) { volverAPuntoSeguro(); invulnerable_ = Const::N2_INVULNERABLE_TRAS_PERDER_ESPADA; }
    mensaje(causa + " Impactos: " + std::to_string(impactos_) + "/3", 3.0);
}

void NivelHuida::soltarEspada(const Vector2D& reaparicion) {
    Jugador& j = *jugador;
    if (!j.consumir(TipoItem::ESPADA)) { mensaje("¡Tercer impacto! Vuelves al último punto seguro."); return; }
    ++vecesSoltoEspada_;
    sonar(Sonido::ESPADA_CAE);
    // La espada sale volando hacia adelante y cae sobre el mismo piso donde reaparece el jugador, un poco más
    // adelante: hay que ir a recogerla. Así nunca queda en un hueco ni detrás de la cámara.
    Vector2D donde = reaparicion;
    for (double dx : {110.0, 70.0, 35.0}) {
        const double x = reaparicion.x + dx;
        const Soporte s = mapa.soporteBajoPies(x - 12.0, x + 12.0, reaparicion.y - 1.0, 1.0);
        const bool agua = mapa.aguaEn(Rectangulo(x - 30.0, reaparicion.y, 60.0, 400.0)) != nullptr;
        if (s.hay && std::fabs(s.y - reaparicion.y) < 0.5 && !agua) { donde.x = x; break; }
    }
    auto it = std::make_unique<Item>(TipoItem::ESPADA, donde);
    items_.push_back(it.get());
    objetos.push_back(std::move(it));
    mensaje("¡Tercer impacto! Se te cayó la espada. Recógela, está justo adelante.", 4.5);
}

bool NivelHuida::pisoFirmeEn(double x, double y) const {
    const double hw = jugador->getAncho() / 2.0 - 2.0, alto = jugador->getAltoNormal();
    const Soporte a = mapa.soporteBajoPies(x - hw, x - hw + 1.0, y - 1.0, 1.0);
    const Soporte b = mapa.soporteBajoPies(x + hw - 1.0, x + hw, y - 1.0, 1.0);
    if (!a.hay || !b.hay || std::fabs(a.y - y) > 0.5 || std::fabs(b.y - y) > 0.5) return false;
    if (mapa.aguaEn(Rectangulo(x - 110.0, y - 10.0, 220.0, 400.0))) return false;
    for (const Toldo* t : toldos_) if (std::fabs(t->getSuperficie().y - y) < 0.5 && t->getSuperficie().intersecta(Rectangulo(x - hw, y - 1.0, 2 * hw, 2.0))) return false;
    return mapa.chocaSolido(Rectangulo(x - hw, y - alto, 2 * hw, alto - 1.0)) == nullptr;
}

Vector2D NivelHuida::puntoDeReaparicion() const {
    const double minX = camara.getPosicion().x + Const::N2_VENTANA_ATRAS + jugador->getAncho() / 2.0 + 40.0;
    if (puntoSeguro_.x >= minX) return puntoSeguro_;
    // El punto seguro quedó detrás de la pantalla (la cámara no retrocede): busca piso firme hacia adelante,
    // primero a la altura del punto seguro y después en la calle.
    for (double x = minX; x < minX + 1200.0; x += 20.0)
        for (double y : {puntoSeguro_.y, Const::N2_CALLE_Y})
            if (pisoFirmeEn(x, y)) return Vector2D(x, y);
    return Vector2D(minX, puntoSeguro_.y);
}

void NivelHuida::volverAPuntoSeguro() {
    const Vector2D destino = puntoDeReaparicion();
    if (toldoContacto_) { toldoContacto_->soltar(); toldoContacto_ = nullptr; }
    jugador->setEnEscalera(false);
    controlador_.olvidarEscalera();
    jugador->setPosicion(destino);
    jugador->setVelocidad({0.0, 0.0});
    jugador->aterrizar(destino.y);
    yMinAire_ = destino.y;
    puntoSeguro_ = destino;
    // los soldados del frente dan un paso atrás para no atraparlo apenas reaparece
    frenteSoldados = std::min(frenteSoldados, destino.x - 320.0);
}

// =============================================================================================
// Fin del nivel y puntaje
// =============================================================================================
void NivelHuida::terminar(EstadoNivel2 e) {
    estado_ = e;
    if (e == EstadoNivel2::VICTORIA) {
        marcarCompletado();
        calcularPuntaje();
        mensaje("¡Lo lograron! El carro arranca con la espada de Bolívar.", 6.0);
        sonar(Sonido::CARRO_ARRANCA);
    } else if (e == EstadoNivel2::DERROTA_FRENTE) {
        sonar(Sonido::CAPTURA);                                       // el frente de soldados lo alcanzó
    }
}

void NivelHuida::calcularPuntaje() {
    puntaje_ = DesglosePuntaje2{};
    puntaje_.base = Const::N2_PUNTOS_BASE;
    puntaje_.tiempo = static_cast<int>(std::max(0.0, Const::N2_TIEMPO_REFERENCIA_S - tiempoEmpleado())) *
                      Const::N2_PUNTOS_POR_SEGUNDO;
    puntaje_.espada = vecesSoltoEspada_ == 0 ? Const::N2_PUNTOS_ESPADA : 0;
    puntaje_.papas = papasRecogidas_ * Const::N2_PUNTOS_PAPAS;
    const bool vencido = comandante && !comandante->estaVivo();
    puntaje_.comandante = vencido ? Const::N2_PUNTOS_COMANDANTE : 0;
    puntaje_.comandanteRapido =
        (vencido && finPelea_ >= 0.0 && finPelea_ - inicioPelea_ <= Const::COMANDANTE_RAPIDO_S) ? Const::N2_PUNTOS_COMANDANTE_RAPIDO : 0;
    puntaje_.total = puntaje_.base + puntaje_.tiempo + puntaje_.espada + puntaje_.papas + puntaje_.comandante +
                     puntaje_.comandanteRapido;
}

void NivelHuida::mensaje(const std::string& t, double seg) {
    mensajes_.push_back(MensajeNivel{t, seg});
    while (mensajes_.size() > 3) mensajes_.pop_front();
}

std::string NivelHuida::razonDerrota() const {
    if (estado_ == EstadoNivel2::DERROTA_FRENTE) return "El frente de soldados te alcanzó.";
    return "";
}

std::string NivelHuida::pista() const {
    const std::string otro = (jugador && jugador->getTipo() == TipoPersonaje::CARTMAN) ? "Butters" : "Cartman";
    if (jugador && !jugador->tieneEspada())
        return otro + " (walkie-talkie): ¡La espada quedó atrás en la calle! Recógela antes de llegar al carro.";
    if (peleaIniciada_ && comandante && comandante->estaVivo())
        return otro + " (walkie-talkie): Rebota en un toldo (salta cuando la lona esté más hundida) y cáele encima.";
    return otro + " (walkie-talkie): Corre a la derecha. Agáchate (S) para que las balas pasen por encima; "
                  "los toldos te lanzan a los tejados.";
}

// =============================================================================================
// Sonido
// =============================================================================================
void NivelHuida::estadoAudio(EstadoAudio& a) const {
    a.musica = (peleaIniciada_ && comandante && comandante->estaVivo()) ? Musica::COMANDANTE : Musica::NIVEL2;
    if (estado_ != EstadoNivel2::EN_CURSO || !jugador) return;          // terminó: callan los bucles
    // la marcha del frente se oye más fuerte cuanto más cerca está
    if (frenteActivo_) a.bucle(Bucle::MARCHA) = std::clamp(1.15 - distanciaAlFrente() / 900.0, 0.12, 1.0);
    for (const auto& pr : proyectiles) {
        const auto* pp = dynamic_cast<const ProyectilParabolico*>(pr.get());
        if (!pp || !pp->estaActivo()) continue;
        const double v = volumenPorDistancia(pp->getPosicion());
        if (!pp->haExplotado()) {                                      // mecha encendida (granada o lata)
            a.bucle(Bucle::MECHA) = std::max(a.bucle(Bucle::MECHA), v);
        } else if (pp->getTipoParabolico() == TipoProyectil::LATA_GAS) { // nube de gas; se apaga en su último segundo
            const double resto = Const::GAS_DURACION - pp->tiempoDesdeExplosion();
            a.bucle(Bucle::GAS) = std::max(a.bucle(Bucle::GAS), v * std::clamp(resto, 0.0, 1.0));
        }
    }
    if (jugador->estaConGas()) a.bucle(Bucle::GAS) = std::max(a.bucle(Bucle::GAS), 0.8);
}
