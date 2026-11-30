#include "AgenteInteligente.h"
#include <algorithm>
#include <cmath>
#include "../niveles/Mapa.h"
#include "../personajes/Jugador.h"
#include "../personajes/Policia.h"

namespace {
std::pair<int, int> celdaDe(const Vector2D& p, int tam) {
    return {static_cast<int>(std::floor((p.y - 1.0) / tam)), static_cast<int>(std::floor(p.x / tam))};
}
double clamp01(double v, double lo = 0.0, double hi = 1.0) { return std::max(lo, std::min(hi, v)); }
Vector2D torso(const Jugador& j) { return {j.getPosicion().x, j.getPosicion().y - j.getAlto() * 0.5}; }
Vector2D ojos(const Policia& g) { return {g.getPosicion().x, g.getPosicion().y - 74.0}; }
}  // namespace

// =============================================================================================
// 1. PERCIBIR
// =============================================================================================
double ModuloPercepcion::alcanceVisionEn(const Vector2D& objetivo, const ContextoAgente& ctx) const {
    if (ctx.iluminado && ctx.iluminado(objetivo)) return alcanceVision * 2.0;     // luz de candelabro: el doble
    if (mapa && mapa->esOscura(objetivo)) return alcanceVision * 0.5;             // cuarto oscuro: la mitad
    return alcanceVision;
}

void ModuloPercepcion::percibir(const Policia& g, const ContextoAgente& ctx) {
    estimulosActuales.clear();
    if (!mapa) mapa = ctx.mapa;
    if (!mapa) return;

    // ---- vista: cono de 35° hacia donde mira, sin muros ni pisos de por medio ----
    const Jugador* j = ctx.jugador;
    if (j && j->estaVivo() && !ctx.jugadorOculto && !ctx.jugadorInvisible) {
        const Vector2D ojo = ojos(g), obj = torso(*j);
        const Vector2D v = obj - ojo;
        const double dist = v.magnitud();
        const double adelante = v.x * g.getDireccionVista();
        bool enCono = dist <= 28.0;                                   // pegado a él lo nota aunque no lo mire
        // el cono se mide hasta el punto del CUERPO más cercano a la altura de los ojos (no hasta el torso): si no,
        // al tenerlo a menos de ~60 px la diferencia ojo‑torso se sale del cono y el guardia «pierde de vista» al
        // jugador que tiene delante
        const double cuerpoArriba = j->getPosicion().y - j->getAlto(), cuerpoAbajo = j->getPosicion().y;
        const double dyCuerpo = ojo.y < cuerpoArriba ? cuerpoArriba - ojo.y : (ojo.y > cuerpoAbajo ? ojo.y - cuerpoAbajo : 0.0);
        if (!enCono && adelante > 0.0) enCono = std::atan2(dyCuerpo, adelante) <= anguloVision;
        const double alcance = alcanceVisionEn(obj, ctx);
        if (enCono && dist <= alcance && mapa->lineaDeVision(ojo, obj)) {
            Estimulo e;
            e.tipo = TipoEstimulo::VISUAL;
            e.posicion = j->getPosicion();
            e.intensidad = 1.0;
            e.confianza = clamp01(1.0 - dist / alcance, 0.3, 1.0);
            e.instante = ctx.tiempo;
            estimulosActuales.push_back(e);
        }
    }

    // ---- oído: el alcance del ruido; un muro o piso de por medio lo deja a la mitad ----
    if (ctx.ruidos) {
        for (const EventoRuido& r : *ctx.ruidos) {
            if (r.intensidad < umbralAuditivo) continue;
            double alc = r.alcance();
            const Vector2D a(g.getPosicion().x, g.getPosicion().y - 50.0), b(r.origen.x, r.origen.y - 20.0);
            if (!mapa->lineaDeVision(a, b)) alc *= factorMuro;
            const double d = g.getPosicion().distancia(r.origen);
            if (d > alc) continue;
            Estimulo e;
            e.tipo = TipoEstimulo::AUDITIVO;
            e.posicion = r.origen;
            e.intensidad = r.intensidad;
            e.confianza = clamp01(1.0 - d / alc, 0.15, 0.95);
            e.instante = ctx.tiempo;
            e.ruido = r.tipo;
            estimulosActuales.push_back(e);
        }
    }
}

// =============================================================================================
// 2. PENSAR
// =============================================================================================
Decision ModuloRazonamiento::decidir(const std::vector<Estimulo>& estimulos, const Policia& g, const ContextoAgente& ctx,
                                     double pDistraccion, double tiempoPersiguiendo, bool& pideAlarma) {
    Decision d;
    d.accion = TipoAccion::PATRULLAR;
    d.intencion = Intencion::NADA;
    d.prioridad = 0.0;
    huboEstimulo = false;
    huboPiedra = false;
    ignoroPiedra = false;
    pideAlarma = false;
    const double dt = ctx.dt;
    Vector2D posIgnorada;

    const Estimulo* vista = nullptr;
    for (const Estimulo& e : estimulos)
        if (e.tipo == TipoEstimulo::VISUAL) vista = &e;

    if (vista) {
        // ---- lo vio: intruso confirmado ----
        huboEstimulo = true;
        sospecha = std::min(100.0, std::max(sospecha, umbralPerseguir + 0.1) + 8.0 * dt);
        ultimaPosSospechosa = vista->posicion;
        hayPosSospechosa = true;
        d.intencion = Intencion::INTRUSO_CONFIRMADO;
        d.destino = vista->posicion;
        d.prioridad = 100.0;
        const Vector2D dd = vista->posicion - g.getPosicion();
        d.accion = (std::fabs(dd.x) <= Policia::DISTANCIA_CAPTURA && std::fabs(dd.y) <= g.getAlto()) ? TipoAccion::CAPTURAR
                                                                                                    : TipoAccion::PERSEGUIR;
    } else {
        // ---- lo que oyó ----
        for (const Estimulo& e : estimulos) {
            if (e.tipo != TipoEstimulo::AUDITIVO) continue;
            if (e.ruido == TipoRuido::OBJETO_LANZADO) {
                if (pDistraccion > umbralDesconfianza) {            // ya aprendió que las piedras son trampas
                    ignoroPiedra = true;
                    posIgnorada = e.posicion;
                    continue;
                }
                sospecha = std::min(100.0, sospecha + 35.0);
                huboPiedra = true;
                posPiedraOida = e.posicion;
            } else {
                switch (e.ruido) {
                    case TipoRuido::PASOS:       sospecha = std::min(100.0, sospecha + 55.0 * e.confianza * dt); break;
                    case TipoRuido::CAIDA:       sospecha = std::min(100.0, sospecha + 30.0); break;
                    case TipoRuido::GRITO:       sospecha = std::min(100.0, sospecha + 60.0); break;
                    case TipoRuido::VIDRIO_ROTO: sospecha = std::min(100.0, sospecha + 75.0); break;
                    default: break;
                }
            }
            huboEstimulo = true;
            ultimaPosSospechosa = e.posicion;
            hayPosSospechosa = true;
            d.intencion = Intencion::POSIBLE_INTRUSO;
        }
        if (!huboEstimulo && ignoroPiedra) {
            d.accion = TipoAccion::MIRAR_HACIA;                     // no cae en el truco: mira hacia donde la lanzaron
            d.intencion = Intencion::POSIBLE_DISTRACCION;
            d.destino = posIgnorada;
            d.prioridad = 10.0;
        } else if (sospecha >= umbralPerseguir && hayPosSospechosa) {
            d.accion = TipoAccion::PERSEGUIR;
            d.destino = ultimaPosSospechosa;
            d.prioridad = 80.0;
        } else if (sospecha >= umbralInvestigar && hayPosSospechosa) {
            d.accion = TipoAccion::IR_A;
            d.destino = ultimaPosSospechosa;
            d.prioridad = 40.0;
        }
    }
    pideAlarma = sospecha > umbralAlarma || tiempoPersiguiendo > tiempoMaxPersecucion;
    return d;
}

// =============================================================================================
// 3. ACTUAR
// =============================================================================================
bool ModuloAccion::irPorRuta(Policia& g, const MapaCuadricula& mapa, const Vector2D& destino, double vel, double dt,
                             bool recalcular) {
    tiempoDesdeRuta += dt;
    const bool destinoCambio = destino.distancia(destinoRuta) > 40.0;
    if (ruta.empty() || destinoCambio || (recalcular && tiempoDesdeRuta > 0.5)) {
        std::vector<Vector2D> pts = mapa.buscarRuta(g.getPosicion(), destino);
        ruta = std::queue<Vector2D>();
        for (const Vector2D& p : pts) ruta.push(p);
        destinoRuta = destino;
        tiempoDesdeRuta = 0.0;
        if (pts.empty()) {                                           // sin camino: se acerca en línea recta
            const bool lleg = g.irHacia(destino, dt, vel, 12.0);
            return lleg;
        }
    }
    while (!ruta.empty()) {
        if (g.caminarA(ruta.front(), dt, vel, 5.0)) {
            ruta.pop();
            continue;                                                // sigue con el siguiente punto en el mismo cuadro
        }
        break;
    }
    if (ruta.empty()) { g.detener(); return true; }
    return false;
}

void ModuloAccion::elegirZonas(const Vector2D& centro, const MapaCuadricula& mapa, const MemoriaAgente* mem, int n) {
    zonasPendientes.clear();
    std::vector<Vector2D> cand = mapa.puntosCaminables(centro, 260.0, 2);
    const int T = mapa.tamCelda();
    auto puntaje = [&](const Vector2D& p) {
        double calor = 0.0;
        if (mem) {
            auto it = mem->mapaCalor.find(celdaDe(p, T));
            if (it != mem->mapaCalor.end()) calor = it->second;
        }
        return p.distancia(centro) - 80.0 * calor;                   // más cerca y más "caliente" = mejor
    };
    std::sort(cand.begin(), cand.end(), [&](const Vector2D& a, const Vector2D& b) { return puntaje(a) < puntaje(b); });
    for (const Vector2D& p : cand) {
        if (static_cast<int>(zonasPendientes.size()) >= n) break;
        bool lejos = true;
        for (const Vector2D& q : zonasPendientes) if (q.distancia(p) < 90.0) lejos = false;
        if (lejos) zonasPendientes.push_back(p);
    }
}

// =============================================================================================
// 4. APRENDER
// =============================================================================================
void ModuloAprendizaje::aprender(const Interaccion& i, const MapaCuadricula* mapa, bool fueRuidoDePiedra) {
    if (!memoria) return;
    memoria->agregarInteraccion(i);
    if (i.estimulo.tipo == TipoEstimulo::VISUAL && mapa && i.resultado.jugadorEncontrado) {
        auto& calor = memoria->mapaCalor[celdaDe(i.estimulo.posicion, mapa->tamCelda())];
        calor = std::min(10.0, calor + 1.0);                         // lo vieron aquí: pasarán más seguido por aquí
        memoria->ultimaPosJugador = i.estimulo.posicion;
    }
    if (fueRuidoDePiedra && i.resultado.terminada) {
        const double resultado = i.resultado.jugadorEncontrado ? 0.0 : 1.0;   // 1 = no había nadie (era una trampa)
        memoria->pDistraccion += eta * (resultado - memoria->pDistraccion);  // P_nueva = P + η·(resultado − P)
        memoria->pDistraccion = clamp01(memoria->pDistraccion);
    }
}

void ModuloAprendizaje::olvidar(double dt) {
    if (!memoria) return;
    const double k = std::max(0.0, 1.0 - factorOlvido * dt);
    for (auto it = memoria->mapaCalor.begin(); it != memoria->mapaCalor.end();) {
        it->second *= k;
        if (it->second < 0.05) it = memoria->mapaCalor.erase(it);
        else ++it;
    }
}

bool ModuloAprendizaje::puntoCaliente(const Vector2D& p, const MapaCuadricula& mapa, double radio, double minimo,
                                      Vector2D& out) const {
    if (!memoria) return false;
    const int T = mapa.tamCelda();
    const auto c0 = celdaDe(p, T);
    double mejor = minimo;
    bool hay = false;
    for (const auto& kv : memoria->mapaCalor) {
        if (kv.second < mejor) continue;
        if (std::abs(kv.first.first - c0.first) > 1) continue;       // misma altura (mismo piso)
        const Vector2D centro(kv.first.second * T + T / 2.0, (kv.first.first + 1) * static_cast<double>(T));
        if (std::fabs(centro.x - p.x) > radio || std::fabs(centro.x - p.x) < 60.0) continue;
        mejor = kv.second;
        out = mapa.puntoCaminableCercano(centro);
        hay = true;
    }
    return hay;
}

// =============================================================================================
// Coordinador: percibir → pensar → actuar → aprender
// =============================================================================================
void AgenteInteligente::notificarAlarma(const Vector2D& posIntruso) {
    razonamiento.sospecha = 100.0;
    razonamiento.ultimaPosSospechosa = posIntruso;
    razonamiento.hayPosSospechosa = true;
    if (estado != EstadoAgente::PERSEGUIR && estado != EstadoAgente::CAPTURA) {
        estado = EstadoAgente::ALERTA;
        accion.limpiarRuta();
        accion.zonasPendientes.clear();
        accion.pausa = 0.0;
        porCalor = false;
    }
}

void AgenteInteligente::reiniciarTrasCaptura() {
    estado = EstadoAgente::PATRULLAR;
    razonamiento.sospecha = 0.0;
    razonamiento.hayPosSospechosa = false;
    accion.limpiarRuta();
    accion.zonasPendientes.clear();
    accion.pausa = 0.0;
    accion.mirarRestante = 0.0;
    accion.regresando = false;
    tiempoPersiguiendo = 0.0;
    investigandoPiedra = false;
    yaVioEnEstaRacha = false;
    porCalor = false;
    tiempoSinVer = 0.0;
}

IconoAgente AgenteInteligente::icono() const {
    switch (estado) {
        case EstadoAgente::PERSEGUIR:
        case EstadoAgente::CAPTURA:
        case EstadoAgente::ALERTA:    return IconoAgente::ALERTA;
        case EstadoAgente::INVESTIGAR: return IconoAgente::SOSPECHA;
        case EstadoAgente::BUSCAR:    return porCalor ? IconoAgente::NINGUNO : IconoAgente::SOSPECHA;
        case EstadoAgente::PATRULLAR:
            return (razonamiento.sospecha >= razonamiento.umbralInvestigar || accion.mirarRestante > 0.0)
                       ? IconoAgente::SOSPECHA : IconoAgente::NINGUNO;
    }
    return IconoAgente::NINGUNO;
}

void AgenteInteligente::actualizar(ContextoAgente& ctx) {
    if (!cuerpo || !ctx.mapa) return;
    Policia& g = *cuerpo;
    const MapaCuadricula& mapa = *ctx.mapa;
    const double dt = ctx.dt;
    percepcion.mapa = ctx.mapa;
    ctx.pideAlarma = false; ctx.vioAlJugador = false; ctx.capturaPedida = false;
    aprendizaje.olvidar(dt);
    accion.enfriamientoCaptura = std::max(0.0, accion.enfriamientoCaptura - dt);

    if (!g.estaVivo()) return;
    if (g.estaAturdido()) { g.detener(); return; }                   // el grito de Butters lo deja quieto

    if (ctx.alarmaNueva) notificarAlarma(ctx.posAlarma);
    if (ctx.alarmaActiva) tiempoPersiguiendo = 0.0;                  // la alarma ya sonó: la cuenta de 3 s vuelve a empezar

    // ---------- 1. percibir ----------
    percepcion.percibir(g, ctx);
    const double veloz = ctx.multVelocidad;

    // ---------- 2. pensar ----------
    bool pideAl = false;
    const double P = aprendizaje.memoria ? aprendizaje.memoria->pDistraccion : 0.2;
    Decision d = razonamiento.decidir(percepcion.estimulosActuales, g, ctx, P, tiempoPersiguiendo, pideAl);
    ultimaDecision = d;
    instanteDecisionActual = ctx.tiempo;
    const bool ve = d.intencion == Intencion::INTRUSO_CONFIRMADO;
    ctx.vioAlJugador = ve;
    if (pideAl && !ctx.alarmaActiva) ctx.pideAlarma = true;
    if (ve) ctx.posAlarma = d.destino;

    // aprender del avistamiento (una vez por racha) y recordar dónde lo vio
    if (ve) {
        tiempoSinVer = 0.0;
        if (!yaVioEnEstaRacha) {
            yaVioEnEstaRacha = true;
            Interaccion it;
            it.estimulo = percepcion.estimulosActuales.empty() ? Estimulo{} : percepcion.estimulosActuales.front();
            it.decision = d;
            it.resultado = ResultadoAccion{true, true, 0.0};
            aprendizaje.aprender(it, &mapa, false);
        }
        if (investigandoPiedra) {                                     // lo encontró mientras revisaba la piedra:
            Interaccion it;                                           // la piedra SÍ era del intruso (resultado = 0)
            it.estimulo.tipo = TipoEstimulo::AUDITIVO;
            it.estimulo.ruido = TipoRuido::OBJETO_LANZADO;
            it.estimulo.posicion = destinoInvestigar;
            it.decision = d;
            it.resultado = ResultadoAccion{true, true, tiempoInvestigando};
            aprendizaje.aprender(it, &mapa, true);
            investigandoPiedra = false;
        }
    } else {
        tiempoSinVer += dt;
        if (tiempoSinVer > 1.5) yaVioEnEstaRacha = false;
    }
    // la sospecha baja sola cuando no pasa nada y está de ronda
    if (!razonamiento.huboEstimulo && estado == EstadoAgente::PATRULLAR)
        razonamiento.sospecha = std::max(0.0, razonamiento.sospecha - razonamiento.bajadaSospecha * dt);

    // ---------- 3. actuar (máquina de estados) ----------
    if (ve) {
        estado = d.accion == TipoAccion::CAPTURAR ? EstadoAgente::CAPTURA : EstadoAgente::PERSEGUIR;
        tiempoPersiguiendo += dt;
        accion.zonasPendientes.clear();
        accion.regresando = false;
        porCalor = false;
        investigandoPiedra = false;
        if (estado == EstadoAgente::CAPTURA) {
            g.mirarHacia(d.destino);
            if (accion.enfriamientoCaptura <= 0.0) { ctx.capturaPedida = true; accion.enfriamientoCaptura = 1.5; }
            g.detener();
        } else {
            accion.irPorRuta(g, mapa, d.destino, accion.velPersecucion * veloz, dt, true);
        }
    } else {
        switch (estado) {
            case EstadoAgente::PERSEGUIR:
            case EstadoAgente::CAPTURA: {
                estado = EstadoAgente::PERSEGUIR;
                const Vector2D objetivo = razonamiento.ultimaPosSospechosa;
                const bool lleg = accion.irPorRuta(g, mapa, objetivo, accion.velPersecucion * veloz, dt, false);
                if (!(razonamiento.sospecha >= razonamiento.umbralPerseguir)) razonamiento.sospecha = razonamiento.umbralPerseguir;
                if (lleg || g.getPosicion().distancia(objetivo) < 20.0 || tiempoSinVer > 4.0) {
                    estado = EstadoAgente::BUSCAR;                    // llegó y no hay nadie: revisa 3 zonas cercanas
                    accion.elegirZonas(objetivo, mapa, aprendizaje.memoria, accion.zonasDeBusqueda);
                    accion.limpiarRuta();
                    accion.pausa = 0.6;
                    porCalor = false;
                }
                break;
            }
            case EstadoAgente::ALERTA: {
                if (!ctx.alarmaActiva) {                                // terminó la alarma: vuelve a su ronda
                    estado = EstadoAgente::PATRULLAR;
                    accion.regresando = true;
                    accion.limpiarRuta();
                    razonamiento.sospecha = 0.0;
                    razonamiento.hayPosSospechosa = false;
                    tiempoPersiguiendo = 0.0;
                    break;
                }
                if (accion.pausa > 0.0) { accion.pausa -= dt; g.detener(); break; }
                if (accion.zonasPendientes.empty()) {
                    const Vector2D centro = razonamiento.hayPosSospechosa ? razonamiento.ultimaPosSospechosa : g.getPosicion();
                    // primero va al lugar del aviso; después revisa zonas alrededor, una y otra vez mientras dure la alarma
                    if (!accion.irPorRuta(g, mapa, centro, accion.velInvestigar * 1.3 * veloz, dt, false)) break;
                    accion.elegirZonas(centro, mapa, aprendizaje.memoria, accion.zonasDeBusqueda);
                    accion.pausa = 0.5;
                    break;
                }
                if (accion.irPorRuta(g, mapa, accion.zonasPendientes.front(), accion.velInvestigar * 1.3 * veloz, dt, false)) {
                    accion.zonasPendientes.erase(accion.zonasPendientes.begin());
                    accion.limpiarRuta();
                    accion.pausa = 0.8;
                }
                break;
            }
            case EstadoAgente::INVESTIGAR: {
                tiempoInvestigando += dt;
                if (d.accion == TipoAccion::PERSEGUIR) { estado = EstadoAgente::PERSEGUIR; investigandoPiedra = false; break; }
                if (accion.pausa > 0.0) {                              // ya llegó: mira alrededor un momento
                    accion.pausa -= dt; g.detener();
                    if (accion.pausa <= 0.0) {
                        if (investigandoPiedra) {
                            Interaccion it;
                            it.estimulo.tipo = TipoEstimulo::AUDITIVO;
                            it.estimulo.ruido = TipoRuido::OBJETO_LANZADO;
                            it.estimulo.posicion = destinoInvestigar;
                            it.decision = d;
                            it.resultado = ResultadoAccion{true, false, tiempoInvestigando};   // nadie: era una trampa
                            aprendizaje.aprender(it, &mapa, true);
                            investigandoPiedra = false;
                        }
                        razonamiento.sospecha = 0.0;
                        razonamiento.hayPosSospechosa = false;
                        estado = EstadoAgente::PATRULLAR;
                        accion.regresando = true;
                        accion.limpiarRuta();
                    }
                    break;
                }
                if (accion.irPorRuta(g, mapa, destinoInvestigar, accion.velInvestigar * veloz, dt, false)) accion.pausa = 1.5;
                break;
            }
            case EstadoAgente::BUSCAR: {
                if (accion.pausa > 0.0) { accion.pausa -= dt; g.detener(); break; }
                if (accion.zonasPendientes.empty()) {
                    razonamiento.sospecha = 0.0;
                    razonamiento.hayPosSospechosa = false;
                    tiempoPersiguiendo = 0.0;
                    porCalor = false;
                    estado = EstadoAgente::PATRULLAR;
                    accion.regresando = true;
                    accion.limpiarRuta();
                    break;
                }
                const double vel = (porCalor ? accion.velPatrulla : accion.velInvestigar) * veloz;
                if (accion.irPorRuta(g, mapa, accion.zonasPendientes.front(), vel, dt, false)) {
                    accion.zonasPendientes.erase(accion.zonasPendientes.begin());
                    accion.limpiarRuta();
                    accion.pausa = porCalor ? 1.2 : 1.0;
                }
                break;
            }
            case EstadoAgente::PATRULLAR: {
                tiempoPersiguiendo = std::max(0.0, tiempoPersiguiendo - dt);
                if (accion.mirarRestante > 0.0) {                      // no cayó en el truco: mira hacia donde lanzaron
                    accion.mirarRestante -= dt; g.detener(); break;
                }
                if (d.accion == TipoAccion::MIRAR_HACIA) {
                    Vector2D hacia = d.destino;
                    if (aprendizaje.memoria && aprendizaje.memoria->ultimaPosJugador.x != 0.0)
                        hacia = aprendizaje.memoria->ultimaPosJugador;   // donde probablemente está quien la lanzó
                    g.mirarHacia(hacia);
                    accion.mirarRestante = 1.5;
                    g.detener();
                    break;
                }
                if (d.accion == TipoAccion::PERSEGUIR) {
                    estado = EstadoAgente::PERSEGUIR; accion.limpiarRuta(); accion.regresando = false; break;
                }
                if (d.accion == TipoAccion::IR_A) {
                    estado = EstadoAgente::INVESTIGAR;
                    destinoInvestigar = d.destino;
                    investigandoPiedra = razonamiento.huboPiedra;
                    tiempoInvestigando = 0.0; tiempoLlegadaPiedra = -1.0;
                    accion.pausa = 0.0; accion.regresando = false; accion.limpiarRuta();
                    break;
                }
                // ---- ronda normal ----
                if (accion.pausa > 0.0) { accion.pausa -= dt; g.detener(); break; }
                if (accion.regresando) {                                // vuelve al punto de su ronda
                    const auto& ronda = g.getRutaPatrulla();
                    if (ronda.empty()) { accion.regresando = false; break; }
                    if (accion.irPorRuta(g, mapa, ronda[static_cast<std::size_t>(g.getIndiceRuta())], accion.velPatrulla * veloz, dt, false))
                        accion.regresando = false;
                    break;
                }
                g.setMultiplicadorRonda(veloz);
                g.patrullar(dt);
                if (g.getIndiceRuta() != ultimoIndiceRonda) {           // llegó a un extremo de su ronda
                    ultimoIndiceRonda = g.getIndiceRuta();
                    accion.pausa = 1.0;                                 // se queda mirando un momento
                    Vector2D caliente;
                    if (aprendizaje.puntoCaliente(g.getPosicion(), mapa, 320.0, 1.5, caliente)) {
                        estado = EstadoAgente::BUSCAR;                  // pasa más seguido por donde suelen verlo
                        porCalor = true;
                        accion.zonasPendientes = {caliente};
                        accion.limpiarRuta();
                    }
                }
                break;
            }
        }
    }
}
