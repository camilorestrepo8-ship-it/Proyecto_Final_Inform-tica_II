#pragma once
// =============================================================================================
// AGENTE INTELIGENTE (Policía guardia, Nivel 1)
//
// Cada guardia ejecuta en cada cuadro el ciclo percibir → pensar → actuar → aprender, con cuatro módulos:
// ModuloPercepcion (cono de visión y oído), ModuloRazonamiento (estado e intención), ModuloAccion (rutas BFS y
// búsqueda) y ModuloAprendizaje (memoria COMPARTIDA entre guardias que no se borra al reintentar).
// Los valores iniciales vienen del documento "Agente_inteligente"; los marcados con (*) son supuestos.
// =============================================================================================
#include <deque>
#include <functional>
#include <map>
#include <queue>
#include <utility>
#include <vector>
#include "../nucleo/EventoRuido.h"
#include "../nucleo/Vector2D.h"

class Policia;
class Jugador;
class MapaCuadricula;

// ---- Enumeraciones ----
enum class EstadoAgente { PATRULLAR, INVESTIGAR, PERSEGUIR, BUSCAR, ALERTA, CAPTURA };
enum class TipoEstimulo { VISUAL, AUDITIVO, AVISO_COMPANERO };
enum class Intencion { INTRUSO_CONFIRMADO, POSIBLE_INTRUSO, POSIBLE_DISTRACCION, NADA };
enum class TipoAccion { PATRULLAR, IR_A, MIRAR_HACIA, PERSEGUIR, BUSCAR_ZONA, DAR_ALARMA, CAPTURAR };
enum class IconoAgente { NINGUNO, SOSPECHA, ALERTA };      // «?» y «!» que se dibujan sobre la cabeza

// Todo lo que el Nivel le cuenta al guardia en cada cuadro (el guardia no toca el Nivel directamente).
struct ContextoAgente {
    double dt = 0.0;
    double tiempo = 0.0;                                    // reloj del nivel (s)
    Jugador* jugador = nullptr;
    const MapaCuadricula* mapa = nullptr;
    const std::vector<EventoRuido>* ruidos = nullptr;       // ruidos publicados en este cuadro
    std::function<bool(const Vector2D&)> iluminado;         // ¿hay luz de candelabro en ese punto?
    bool jugadorOculto = false;                             // escondido en un armario sin que nadie lo viera entrar
    bool jugadorInvisible = false;                          // tras una captura: unos segundos de gracia
    bool alarmaActiva = false;
    bool alarmaNueva = false;                               // la alarma sonó justo ahora (avisa a los compañeros)
    Vector2D posAlarma;                                     // última posición conocida del intruso
    double multVelocidad = 1.0;                             // las rondas se aceleran con cada nivel de alerta
    // ---- salidas ----
    bool pideAlarma = false;                                // el guardia da la alarma
    bool vioAlJugador = false;                              // en este cuadro tuvo contacto visual
    bool capturaPedida = false;                             // está pegado al jugador y lo atrapa
};

// ---- Datos que circulan entre los módulos ----
struct Estimulo {                       // lo que el guardia nota (Percibir → Pensar)
    TipoEstimulo tipo = TipoEstimulo::VISUAL;
    Vector2D posicion;
    double intensidad = 0.0;            // qué tan fuerte fue
    double confianza = 0.0;             // qué tan seguro está (más cerca = más seguro)
    double instante = 0.0;
    TipoRuido ruido = TipoRuido::PASOS; // solo si es AUDITIVO: qué sonó (una piedra no es lo mismo que unos pasos)
};

struct Decision {                       // lo que decide hacer (Pensar → Actuar)
    TipoAccion accion = TipoAccion::PATRULLAR;
    Vector2D destino;
    double prioridad = 0.0;
    Intencion intencion = Intencion::NADA;
};

struct ResultadoAccion {                // cómo le fue (Actuar → Aprender)
    bool terminada = false;
    bool jugadorEncontrado = false;
    double duracion = 0.0;
};

struct Interaccion {                    // una situación vivida (se guardan las últimas 50)
    Estimulo estimulo;
    Decision decision;
    ResultadoAccion resultado;
};

// ---- Memoria compartida por TODOS los guardias (no se borra al capturar al jugador) ----
class MemoriaAgente {
public:
    static constexpr int MAX_HISTORIAL = 50;

    // Guarda una situación y descarta la más vieja si pasa de 50.
    void agregarInteraccion(const Interaccion& i) {
        historial.push_back(i);
        while (static_cast<int>(historial.size()) > MAX_HISTORIAL) historial.pop_front();
    }

    std::map<std::pair<int, int>, double> mapaCalor;   // (fila, col) → qué tanto han visto al jugador ahí
    double pDistraccion = 0.2;                         // P: qué tan seguido cree que las piedras son trampas
    std::deque<Interaccion> historial;
    Vector2D ultimaPosJugador;
};

// ---- Módulo 1: PERCIBIR ----
class ModuloPercepcion {
public:
    double anguloVision = 35.0 * 3.14159265358979323846 / 180.0;  // 35° hacia arriba y hacia abajo
    double alcanceVision = 160.0;                       // px (la mitad a oscuras, el doble con luz)
    double umbralAuditivo = 0.05;                       // (*) intensidad mínima que logra oír (los pasos de Butters son 0,6)
    double factorMuro = 0.5;                            // un muro o piso de por medio deja la mitad del ruido
    const MapaCuadricula* mapa = nullptr;               // para la línea de visión
    std::vector<Estimulo> estimulosActuales;            // lo que notó en este instante

    // Mira (cono de 35°, solo hacia donde mira, sin muros ni pisos) y escucha (alcance del ruido; un muro o piso
    // de por medio deja la mitad) y deja el resultado en estimulosActuales.
    void percibir(const Policia& cuerpo, const ContextoAgente& ctx);
    double alcanceVisionEn(const Vector2D& objetivo, const ContextoAgente& ctx) const;   // ×0,5 oscuro · ×2 con luz
};

// ---- Módulo 2: PENSAR ----
class ModuloRazonamiento {
public:
    double sospecha = 0.0;                              // 0..100
    double umbralInvestigar = 30.0;
    double umbralPerseguir = 70.0;
    double umbralAlarma = 90.0;
    double tiempoMaxPersecucion = 3.0;                  // s: más que esto → da la alarma
    double umbralDesconfianza = 0.6;                    // si P > 0,6 ignora el ruido de las piedras
    double bajadaSospecha = 5.0;                        // (*) puntos/s cuando no pasa nada
    Vector2D ultimaPosSospechosa;                       // dónde fue lo último raro que notó
    bool hayPosSospechosa = false;
    bool ignoroPiedra = false;                          // en este cuadro decidió no caer en el truco de la piedra
    bool huboEstimulo = false;                          // en este cuadro notó algo (si no, la sospecha baja)
    bool huboPiedra = false;                            // el estímulo que sigue es el ruido de una piedra
    Vector2D posPiedraOida;

    // Interpreta los estímulos: sube la sospecha y elige la mejor respuesta (Decision). La sospecha baja sola
    // cuando no pasa nada (lo hace el coordinador, porque depende del estado del guardia).
    Decision decidir(const std::vector<Estimulo>& estimulos, const Policia& cuerpo, const ContextoAgente& ctx,
                     double pDistraccion, double tiempoPersiguiendo, bool& pideAlarma);
};

// ---- Módulo 3: ACTUAR ----
class ModuloAccion {
public:
    std::queue<Vector2D> ruta;                          // camino por recorrer (BFS sobre la cuadrícula)
    double velPatrulla = 60.0;                          // px/s
    double velInvestigar = 90.0;
    double velPersecucion = 140.0;
    double distanciaCaptura = 20.0;                     // px
    int zonasDeBusqueda = 3;                            // lugares que revisa cerca de la última posición vista
    std::vector<Vector2D> zonasPendientes;              // zonas por revisar en la búsqueda actual
    double pausa = 0.0;                                 // espera (s) al llegar a un punto
    Vector2D destinoRuta;                               // hacia dónde se calculó la ruta actual
    double tiempoDesdeRuta = 1e9;                       // para recalcular la ruta de vez en cuando
    double mirarRestante = 0.0;
    double enfriamientoCaptura = 0.0;
    bool regresando = false;                            // vuelve a su ronda después de una persecución

    // Camina por el camino más corto (BFS, con escaleras) hacia 'destino'. true cuando ya llegó.
    bool irPorRuta(Policia& cuerpo, const MapaCuadricula& mapa, const Vector2D& destino, double vel, double dt,
                   bool recalcular);
    // Escoge hasta n zonas caminables cerca de 'centro' para revisarlas (prefiere donde suelen ver al jugador).
    void elegirZonas(const Vector2D& centro, const MapaCuadricula& mapa, const class MemoriaAgente* memoria, int n);
    void limpiarRuta() { ruta = std::queue<Vector2D>(); tiempoDesdeRuta = 1e9; }
};

// ---- Módulo 4: APRENDER ----
class ModuloAprendizaje {
public:
    MemoriaAgente* memoria = nullptr;                   // compartida entre guardias
    double eta = 0.25;                                  // P_nueva = P + η·(resultado − P)
    double factorOlvido = 0.02;                         // (*) enfriamiento del mapa de calor por segundo

    // Guarda la situación, marca el mapa de calor donde vio al jugador y ajusta P(distracción).
    void aprender(const Interaccion& i, const MapaCuadricula* mapa, bool fueRuidoDePiedra);
    void olvidar(double dt);                            // enfría el mapa de calor
    // Punto caliente cercano a p (misma altura aprox.), para desviar la ronda hacia donde suelen verlo.
    bool puntoCaliente(const Vector2D& p, const MapaCuadricula& mapa, double radio, double minimo, Vector2D& out) const;
};

// ---- Coordinador ----
class AgenteInteligente {
public:
    explicit AgenteInteligente(Policia* cuerpo = nullptr) : cuerpo(cuerpo) {}

    Policia* cuerpo = nullptr;
    ModuloPercepcion percepcion;
    ModuloRazonamiento razonamiento;
    ModuloAccion accion;
    ModuloAprendizaje aprendizaje;
    EstadoAgente estado = EstadoAgente::PATRULLAR;
    Decision ultimaDecision;
    double tiempoPersiguiendo = 0.0;                    // s seguidos persiguiendo
    double instanteDecisionActual = 0.0;

    // ---- ciclo completo: percibir → pensar → actuar → aprender (se llama una vez por cuadro) ----
    void actualizar(ContextoAgente& ctx);
    void notificarAlarma(const Vector2D& posIntruso);   // otro guardia dio la alarma: pasa a buscar
    void reiniciarTrasCaptura();                        // vuelve a la ronda (la MEMORIA no se borra)
    IconoAgente icono() const;
    double sospechaActual() const { return razonamiento.sospecha; }
    bool estaPersiguiendo() const { return estado == EstadoAgente::PERSEGUIR || estado == EstadoAgente::CAPTURA; }

    // Estado interno del seguimiento de un estímulo para aprender del resultado (¿era una trampa?)
    bool porCalor = false;                              // la búsqueda actual es un desvío hacia un punto caliente
    bool yaVioEnEstaRacha = false;                      // para marcar el mapa de calor una vez por avistamiento
    int ultimoIndiceRonda = -1;
    double tiempoInvestigando = 0.0;
    Vector2D destinoInvestigar;
    bool investigandoPiedra = false;
    Vector2D posPiedra;
    double tiempoLlegadaPiedra = -1.0;
    bool jugadorVistoEnPiedra = false;
    double tiempoSinVer = 0.0;
};
