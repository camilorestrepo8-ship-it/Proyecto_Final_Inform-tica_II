#pragma once
// =============================================================================================
// NIVEL 1 — Infiltración en la Quinta (sigilo, plataformas, vista lateral FIJA por sala).
//
// Aquí vive toda la lógica jugable del nivel, sin Qt: carga el mapa JSON, mueve al jugador con sus físicas
// (salto, caída, escaleras, fricción del encerado), maneja candelabros, reflector, piedras, objetos,
// guardias con agente inteligente, alarma, capturas, reloj de 4 minutos, victoria y derrota.
// La interfaz gráfica solo lee el estado de esta clase y le pasa la entrada del jugador (EntradaJugador).
// =============================================================================================
#include <deque>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "../agente/PerfilDificultad.h"
#include "ControladorJugador.h"
#include "EntradaJugador.h"
#include "Nivel.h"
#include "../agente/AgenteInteligente.h"
#include "../entorno/Candelabro.h"
#include "../entorno/Escondite.h"
#include "../entorno/Item.h"
#include "../entorno/PisoEncerado.h"
#include "../entorno/ProyectilParabolico.h"
#include "../entorno/Reflector.h"
#include "../personajes/Policia.h"

enum class EstadoNivel1 { EN_CURSO, VICTORIA, DERROTA_TIEMPO, DERROTA_CAPTURAS };

struct OndaRuido {                // círculo que crece cuando suena algo (ondas_ruido.png)
    Vector2D pos;
    double radioMax = 0.0;
    double edad = 0.0;
    double duracion = 0.7;
    TipoRuido tipo = TipoRuido::PASOS;
};

struct DesglosePuntaje {
    int base = 0, tiempo = 0, sinAlarma = 0, papas = 0, bonusPapas = 0, total = 0;
};

class NivelInfiltracion : public Nivel {
public:
    NivelInfiltracion();
    ~NivelInfiltracion() override;

    // Arma el nivel desde el JSON. 'memoria' es la memoria compartida de los guardias: pertenece al GestorJuego y
    // NO se borra al reintentar (los guardias recuerdan lo aprendido). Devuelve false si falla la carga.
    bool inicializar(const std::string& rutaJson, std::unique_ptr<Jugador> j, MemoriaAgente* memoria,
                     std::string* error = nullptr);
    // Un cuadro de juego (dt en segundos; se recomienda dt <= 1/60).
    void actualizar(double dt, const EntradaJugador& in) override;

    // ---------- estado ----------
    EstadoNivel1 estado() const { return estado_; }
    bool terminado() const override { return estado_ != EstadoNivel1::EN_CURSO; }
    bool esVictoria() const override { return estado_ == EstadoNivel1::VICTORIA; }
    MapaCuadricula& getMapa() { return mapa; }
    const MapaCuadricula& getMapa() const { return mapa; }
    int getCapturas() const { return capturas; }
    // Una captura: +1 captura y −20 s. Devuelve true si ya son 3 (derrota).
    bool registrarCaptura() {
        ++capturas;
        penalizar(Const::PENALIZACION_CAPTURA);
        return capturas >= Const::CAPTURAS_MAX;
    }
    int getNivelAlerta() const { return nivelAlerta; }
    bool alarmaActiva() const { return alarmaActiva_; }
    double alarmaRestante() const { return alarma.tiempoRestante(); }
    int alarmasDisparadas() const { return alarmasDisparadas_; }
    bool tieneEspada() const { return espadaObtenida; }
    bool puertaAbierta() const { return puertaAbierta_; }
    bool jugadorInvulnerable() const { return invulnerable_ > 0.0; }
    double invulnerableRestante() const { return invulnerable_; }
    int papasRecogidas() const { return papasRecogidas_; }
    int papasTotales() const { return papasTotales_; }
    const DesglosePuntaje& puntaje() const { return puntaje_; }
    std::string pista() const;                                  // pista del walkie-talkie según el avance
    std::string razonDerrota() const;

    // ---------- lo que necesita el dibujo ----------
    const std::vector<Policia*>& guardias() const { return guardias_; }
    const std::vector<Item*>& items() const { return items_; }
    const std::vector<Candelabro*>& candelabros() const { return candelabros_; }
    const std::vector<Escondite*>& escondites() const { return escondites_; }
    Reflector* reflector() const { return reflector_; }
    Vitrina* getVitrina() const { return vitrina; }
    const std::list<std::unique_ptr<Proyectil>>& getProyectiles() const { return proyectiles; }
    const std::vector<OndaRuido>& ondas() const { return ondas_; }
    const std::deque<MensajeNivel>& mensajes() const override { return mensajes_; }
    const std::vector<Vector2D>& trayectoria() const { return trayectoria_; }
    double cargaLanzamiento() const { return carga_; }
    bool estaApuntando() const { return apuntando_; }
    const Rectangulo& cajaPuerta() const { return cajaPuerta_; }
    Vector2D getCheckpoint() const { return checkpoint_; }
    const Escondite* esconditeActual() const { return esconditeActual_; }
    double tiempoMundo() const override { return tiempoMundo_; }
    // Música (normal o de alarma) y bucles: la sirena durante la alarma y el tic-tac en los últimos 30 s.
    void estadoAudio(EstadoAudio& a) const override;
    bool jugadorVisto() const { return vistoEsteCuadro_; }

    // ---------- utilidades de prueba ----------
    void setGuardiasActivos(bool v) { guardiasActivos_ = v; }
    // Dificultad: aplica el perfil a todos los guardias (y a los refuerzos que lleguen después).
    void setDificultad(Dificultad d);
    Dificultad getDificultad() const { return perfil_.nivel; }
    const PerfilDificultad& getPerfil() const { return perfil_; }
    void teletransportarJugador(const Vector2D& pies);
    // Solo para herramientas/pruebas: devuelve el reloj a 4:00 y el estado a EN_CURSO (sin tocar capturas ni puntaje).
    void reiniciarRelojParaPruebas() { reloj.reiniciar(Const::DURACION_NIVEL1); estado_ = EstadoNivel1::EN_CURSO; }
    void forzarAlarma(const Vector2D& pos) { dispararAlarma(pos); }
    void forzarFinParaPruebas(EstadoNivel1 e) { terminar(e); }

private:
    // inicialización
    void crearObjetos(const Json& datos);
    void crearGuardias(const Json& datos);
    Policia* crearGuardia(std::vector<Vector2D> ruta, bool invertirSiCercaDelSpawn);
    // jugador
    void actualizarJugador(const EntradaJugador& in, double dt);
    void interactuar();
    void usarHabilidad();
    void recogerItems();
    void actualizarLanzamiento(const EntradaJugador& in, double dt);
    // mundo
    void actualizarProyectiles(double dt);
    void actualizarGuardias(double dt);
    void actualizarReflector();
    void actualizarAlarma(double dt);
    void dispararAlarma(const Vector2D& pos);
    void finalizarAlarma();
    void capturar(Policia& g);
    void reaparecerTrasCaptura();
    void spawnGuardiaExtra();
    void publicarRuidosJugador(double dt);
    void agregarOnda(const EventoRuido& e);
    void mensaje(const std::string& t, double seg = 3.5);
    void terminar(EstadoNivel1 e);
    void calcularPuntaje();
    bool cerca(const Vector2D& pies, double alcance) const;
    void sonarCambioDeIcono(const Policia& g);

    MapaCuadricula mapa;
    Vitrina* vitrina = nullptr;
    int nivelAlerta = 0;                 // sube con cada alarma en la que lo vieron (guardias más rápidos, uno más)
    Temporizador alarma;                 // 30 s
    bool espadaObtenida = false;
    int capturas = 0;

    EstadoNivel1 estado_ = EstadoNivel1::EN_CURSO;
    MemoriaAgente* memoria_ = nullptr;
    std::string rutaJson_;
    Vector2D spawn_;
    Vector2D checkpoint_;
    std::pair<int, int> salaCheckpoint_{-1, -1};
    double tiempoMundo_ = 0.0;
    bool guardiasActivos_ = true;

    std::vector<Policia*> guardias_;
    std::vector<Vector2D> inicioGuardias_;
    std::vector<std::vector<Vector2D>> rutasGuardias_;
    std::vector<Item*> items_;
    std::vector<Candelabro*> candelabros_;
    std::vector<Escondite*> escondites_;
    Reflector* reflector_ = nullptr;
    PisoEncerado* pisoEncerado_ = nullptr;
    Escondite* esconditeActual_ = nullptr;
    Rectangulo cajaPuerta_;
    bool puertaAbierta_ = false;
    ControladorJugador controlador_;      // movimiento común a los dos niveles (suelo, saltos, escaleras, colisiones)

    bool alarmaActiva_ = false;
    bool alarmaNueva_ = false;
    bool vistoDuranteAlarma_ = false;
    double enfriamientoAlarma_ = 0.0;
    int alarmasDisparadas_ = 0;
    Vector2D posAlarma_;
    bool vistoEsteCuadro_ = false;
    bool vistoAntes_ = false;
    Vector2D ultimaPosVista_;
    double invulnerable_ = 0.0;

    int papasRecogidas_ = 0;
    int papasTotales_ = 0;
    DesglosePuntaje puntaje_;

    double carga_ = 0.0;
    bool apuntando_ = false;
    std::vector<Vector2D> trayectoria_;
    std::vector<OndaRuido> ondas_;
    std::deque<MensajeNivel> mensajes_;
    double relojPasos_ = 0.0;
    double avisoSalida_ = 0.0;
    std::vector<EventoRuido> ruidosCuadro_;

    // sonido: último icono («?» / «!») de cada guardia, para sonar solo cuando cambia
    std::map<const Policia*, IconoAgente> iconos_;
    PerfilDificultad perfil_ = PerfilDificultad::de(Dificultad::NORMAL);
    double enfriaSospecha_ = 0.0, enfriaAlerta_ = 0.0;    // que varios guardias no hablen a la vez
};
