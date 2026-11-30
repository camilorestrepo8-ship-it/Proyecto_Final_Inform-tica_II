#pragma once
// =============================================================================================
// NIVEL 2 — Huida por las calles (plataformas con SCROLL HORIZONTAL continuo y fondo en parallax).
//
// Cartman o Butters escapan con la espada de Bolívar por cinco tramos de calle de 1280×720 (balcones, caño y
// tejados, plazuela, obra y huida final). Los tramos esperan en una cola (std::deque) y se activan cuando la cámara
// se acerca; los que quedan atrás se descartan. Detrás viene un frente de soldados cada vez más rápido: si alcanza
// al jugador, se pierde. Los soldados disparan balas de goma (rectas: se esquivan saltando o agachándose) y lanzan
// latas de gas (tiro parabólico con rebote; la nube frena y nubla la vista 3 s). Los toldos son trampolines
// masa–resorte (F = −k·y − b·v): saltar justo cuando están más hundidos lanza más alto. El paraguas frena la caída
// (v_max = m·g/b). Al final espera el Comandante: se le vence cayéndole encima tres veces desde lo alto.
// Tres impactos (balas, granadas, soldados, caer al caño o a la zanja) hacen soltar la espada y volver al último
// punto seguro. Se gana tocando el carro de escape CON la espada.
// Igual que el Nivel 1, no sabe nada de Qt: la interfaz lee su estado y le pasa la entrada (EntradaJugador).
// =============================================================================================
#include <deque>
#include <memory>
#include <string>
#include <vector>
#include "ControladorJugador.h"
#include "EntradaJugador.h"
#include "Nivel.h"
#include "../entorno/Barricada.h"
#include "../entorno/Item.h"
#include "../entorno/ProyectilParabolico.h"
#include "../entorno/Toldo.h"
#include "../personajes/Comandante.h"
#include "../personajes/Soldado.h"

enum class EstadoNivel2 { EN_CURSO, VICTORIA, DERROTA_FRENTE };

struct DesglosePuntaje2 {
    int base = 0, tiempo = 0, espada = 0, papas = 0, comandante = 0, comandanteRapido = 0, total = 0;
};

// Un enemigo descrito en el JSON que aparece cuando su tramo entra a la cola de tramos visibles.
struct AparicionEnemigo {
    bool esComandante = false;
    Vector2D pos;
    AccionSoldado accion = AccionSoldado::AUTOMATICA;
};

class NivelHuida : public Nivel {
public:
    NivelHuida();
    ~NivelHuida() override;

    // Arma el nivel desde el JSON (assets/json/nivel2_colisiones.json). El jugador llega con la espada.
    bool inicializar(const std::string& rutaJson, std::unique_ptr<Jugador> j, std::string* error = nullptr);

    // ---- interfaz común de Nivel ----
    void actualizar(double dt, const EntradaJugador& in) override;
    bool terminado() const override { return estado_ != EstadoNivel2::EN_CURSO; }
    bool esVictoria() const override { return estado_ == EstadoNivel2::VICTORIA; }
    double tiempoMundo() const override { return tiempoMundo_; }
    const std::deque<MensajeNivel>& mensajes() const override { return mensajes_; }
    // Música (calle o pelea con el Comandante) y bucles: marcha del frente, gas, mecha de granadas y latas.
    void estadoAudio(EstadoAudio& a) const override;

    // ---- estado (lo lee la interfaz para dibujar, y las pruebas) ----
    EstadoNivel2 getEstado() const { return estado_; }
    std::string razonDerrota() const;
    std::string pista() const;                                   // tecla H: consejo por el walkie-talkie
    const DesglosePuntaje2& puntaje() const { return puntaje_; }

    const MapaCuadricula& getMapa() const { return mapa; }
    const std::deque<Tramo>& tramosVisibles() const { return tramos; }
    const std::deque<Tramo>& tramosPendientes() const { return tramosPendientes_; }
    int tramosDescartados() const { return tramosDescartados_; }
    const Tramo* tramoActual() const;                              // el tramo donde está el jugador
    const std::vector<CapaParallax>& getCapas() const { return capas; }

    double getFrente() const { return frenteSoldados; }            // x del frente de soldados
    double getVelocidadFrente() const { return velFrente_; }
    double distanciaAlFrente() const;                              // px entre el frente y el jugador
    double getDistanciaRecorrida() const { return distanciaRecorrida; }
    double getDistanciaMeta() const { return distanciaMeta; }
    double progreso() const;                                       // 0..1

    int getImpactos() const { return impactos_; }
    int vecesSoltoEspada() const { return vecesSoltoEspada_; }
    bool jugadorTieneEspada() const { return jugador && jugador->tieneEspada(); }
    double getInvulnerabilidad() const { return invulnerable_; }
    Vector2D getPuntoSeguro() const { return puntoSeguro_; }
    int getPapasRecogidas() const { return papasRecogidas_; }
    int getPapasTotales() const { return papasTotales_; }

    const std::vector<Toldo*>& getToldos() const { return toldos_; }
    const std::vector<Barricada*>& getBarricadas() const { return barricadas_; }
    const std::vector<Item*>& getItems() const { return items_; }
    const std::vector<Vector2D>& getCajas() const { return cajas_; }   // cajas sueltas (pies), 80×80 px
    std::vector<const Soldado*> soldados() const;                  // soldados vivos y activos (sin el Comandante)
    const Comandante* getComandante() const { return comandante; }
    bool peleaIniciada() const { return peleaIniciada_; }
    double comandanteInvulnerable() const { return comandanteInv_; }
    const std::list<std::unique_ptr<Proyectil>>& getProyectiles() const { return proyectiles; }
    Rectangulo getZonaMeta() const { return zonaMeta_; }
    Vector2D getPosCarro() const { return posCarro_; }
    Vector2D getPosBandera() const { return posBandera_; }
    const Toldo* toldoEnContacto() const { return toldoContacto_; }
    double alturaMaximaDelSalto() const;                           // px sobre la calle alcanzados en el aire actual

    double tiempoDesdeOrden() const { return tiempoMundo_ - tOrden_; }   // el Comandante llamó refuerzos hace…
    struct Explosion { Vector2D pos; double edad = 0.0; };          // destello de granada (solo para el dibujo)
    const std::vector<Explosion>& explosiones() const { return explosiones_; }

    // ---- solo para herramientas y pruebas ----
    void forzarFinParaPruebas(EstadoNivel2 e) { terminar(e); }
    void setFrenteActivo(bool v) { frenteActivo_ = v; }            // el frente deja de avanzar
    void setFrente(double x) { frenteSoldados = x; }
    void setEnemigosActivos(bool v) { enemigosActivos_ = v; }      // no disparan ni empujan (los pisotones sí valen)
    void teletransportarJugador(const Vector2D& pies);

private:
    void cargarTramos(const Json& datos);
    void crearObjetos(const Json& datos);
    void actualizarTramos();
    void activarTramo(const Tramo& t);
    void actualizarJugador(const EntradaJugador& in, double dt);
    void actualizarToldoContacto(const EntradaJugador& in, double dt);
    Toldo* toldoBajo(const Jugador& j);
    void usarHabilidad();
    void interactuar();
    void actualizarBarricadas(double dt);
    void recogerItems();
    void actualizarEnemigos(double dt);
    void actualizarComandante(double dt);
    void contactoConEnemigos();
    void actualizarProyectiles(double dt);
    void actualizarFrente(double dt);
    void actualizarPuntoSeguro(double dt);
    void revisarAguaYCaidas();
    void revisarMeta();

    void recibirImpacto(const std::string& causa, bool porCaida = false);
    void soltarEspada(const Vector2D& reaparicion);
    void volverAPuntoSeguro();
    Vector2D puntoDeReaparicion() const;              // punto seguro, o el piso firme visible más cercano
    bool pisoFirmeEn(double x, double y) const;       // piso bajo toda la caja, sin agua cerca, sin techo encima
    void terminar(EstadoNivel2 e);
    void calcularPuntaje();
    void mensaje(const std::string& t, double seg = 3.5);

    MapaCuadricula mapa;
    ControladorJugador controlador_;
    EstadoNivel2 estado_ = EstadoNivel2::EN_CURSO;
    double tiempoMundo_ = 0.0;

    // avance
    double distanciaRecorrida = 0.0;
    double distanciaMeta = 6010.0;
    std::deque<Tramo> tramosPendientes_;          // cola de plantillas que todavía no entran a la pantalla
    std::deque<Tramo> tramos;                     // tramos activos (los que se ven o están por verse)
    int tramosDescartados_ = 0;
    std::vector<std::vector<AparicionEnemigo>> apariciones_;   // por plantilla de tramo
    std::vector<CapaParallax> capas;              // cielo 0,1 · montañas 0,25 · ciudad 0,5

    // frente de soldados
    double frenteSoldados = Const::N2_FRENTE_INICIAL;
    double velFrente_ = Const::N2_FRENTE_VEL_INICIAL;
    bool frenteActivo_ = true;
    bool enemigosActivos_ = true;

    // objetos (los punteros apuntan a elementos de 'objetos' o 'enemigos', que son sus dueños)
    std::vector<Toldo*> toldos_;
    std::vector<Barricada*> barricadas_;
    std::vector<Item*> items_;
    std::vector<Vector2D> cajas_;
    Comandante* comandante = nullptr;
    Toldo* toldoContacto_ = nullptr;
    Rectangulo zonaMeta_;
    Vector2D posCarro_, posBandera_;

    // jugador
    int impactos_ = 0;
    int vecesSoltoEspada_ = 0;
    double invulnerable_ = 0.0;
    Vector2D puntoSeguro_;
    double tempSeguro_ = 0.0;
    double yMinAire_ = 0.0;                       // y más alta (menor) alcanzada desde que dejó el piso
    int papasRecogidas_ = 0;
    int papasTotales_ = 0;

    // Comandante
    bool peleaIniciada_ = false;
    double inicioPelea_ = 0.0;
    double finPelea_ = -1.0;
    double comandanteInv_ = 0.0;
    double dirPatrulla_ = -1.0;
    double tOrden_ = -100.0;
    std::vector<Explosion> explosiones_;

    // avisos (para no repetir el mismo mensaje cada cuadro)
    double avisoMeta_ = 0.0, avisoPisoton_ = 0.0, avisoBarricada_ = 0.0, avisoGas_ = 0.0;
    bool avisoParaguasDado_ = false, avisoToldoDado_ = false;

    DesglosePuntaje2 puntaje_;
    std::deque<MensajeNivel> mensajes_;
};
