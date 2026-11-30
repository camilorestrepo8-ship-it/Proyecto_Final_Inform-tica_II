#pragma once
// =============================================================================================
// APLICACIÓN (sin Qt): máquina de estados del juego (menú, selección de personaje, partida, pausa, victoria y
// derrota), entrada de teclado/mouse ya traducida a «teclas lógicas», paso de tiempo fijo y dibujo a una Escena.
// La capa Qt (src/qt) solo reenvía eventos a esta clase y pinta la Escena que ella produce.
// =============================================================================================
#include <memory>
#include <string>
#include <vector>
#include "../gui/Dibujo.h"
#include "../gui/RenderNivel1.h"
#include "../gui/RenderNivel2.h"
#include "../gui/Recursos.h"
#include "../niveles/GestorJuego.h"
#include "../niveles/NivelHuida.h"
#include "../niveles/NivelInfiltracion.h"
#include "../nucleo/Sonidos.h"

enum class Tecla {
    IZQUIERDA, DERECHA, ARRIBA, ABAJO,      // A/D/W/S o flechas
    SALTO,                                   // espacio
    CORRER,                                  // shift
    INTERACTUAR,                             // E
    HABILIDAD,                               // Q
    PAUSA,                                   // P o Esc (en el menú: volver)
    ACEPTAR,                                 // Enter
    PISTA,                                   // H (walkie-talkie)
    CONOS,                                   // F1
    COLISIONES,                              // F2
    SKIN,                                    // T (atuendo secreto, solo si está desbloqueado)
    SILENCIO                                 // M (apaga / enciende todo el sonido)
};

class Aplicacion {
public:
    static constexpr double PASO = 1.0 / 120.0;       // paso fijo de la simulación

    explicit Aplicacion(std::string raizAssets, std::string archivoProgreso = "");
    bool iniciar(std::string* error = nullptr);       // carga imágenes/JSON y el progreso guardado

    // ---- entrada (coordenadas del mouse en el sistema lógico 1280×720) ----
    void teclaPresionada(Tecla t);
    void teclaSoltada(Tecla t);
    void mouseMovido(double x, double y);
    void mouseBoton(bool presionado, double x, double y);
    void perdioFoco();                                // pausa automática al salir de la ventana

    // ---- bucle ----
    void actualizar(double dtReal);
    void dibujar(Escena& e) const;

    // ---- consulta (pruebas y capa Qt) ----
    EstadoJuego estado() const { return estado_; }
    bool quiereSalir() const { return salir_; }
    GestorJuego& gestor() { return gestor_; }
    const GestorJuego& gestor() const { return gestor_; }
    Nivel* nivelActual() { return nivel_.get(); }
    const Nivel* nivelActual() const { return nivel_.get(); }
    int numeroNivel() const { return nivel_ ? nivel_->getNumero() : 0; }
    // El nivel en juego con su tipo concreto (nullptr si se está jugando el otro o ninguno).
    NivelInfiltracion* nivel() { return dynamic_cast<NivelInfiltracion*>(nivel_.get()); }
    const NivelInfiltracion* nivel() const { return dynamic_cast<const NivelInfiltracion*>(nivel_.get()); }
    NivelHuida* nivel2() { return dynamic_cast<NivelHuida*>(nivel_.get()); }
    const NivelHuida* nivel2() const { return dynamic_cast<const NivelHuida*>(nivel_.get()); }
    const Recursos& recursos() const { return rec_; }
    TipoPersonaje personajeElegido() const { return gestor_.getPersonajeElegido(); }
    bool mostrandoControles() const { return controles_; }
    bool avisoDesbloqueoVisible() const { return avisoDesbloqueo_; }
    std::string claveSprite() const;                  // «cartman», «butters» o «cartman_dictador»

    // ---- sonido (la capa Qt los pide cada cuadro y los reproduce) ----
    std::vector<EventoSonido> tomarSonidos();         // efectos nuevos de los menús y del nivel (vacío si está en silencio)
    EstadoAudio estadoAudio() const;                  // música y bucles que deben sonar ahora
    bool silenciado() const { return silencio_; }
    void setAudioDisponible(bool v) { audioDisponible_ = v; }   // false si se compiló sin Qt Multimedia
    bool audioDisponible() const { return audioDisponible_; }

    const std::string& errorCarga() const { return errorCarga_; }

private:
    struct Boton { double x, y, w, h; std::string texto; int id; bool activo = true; };
    enum Id { JUGAR = 1, COMO_SE_JUEGA, SALIR, VOLVER, CARTMAN, BUTTERS, EMPEZAR, CONTINUAR, REINICIAR, MENU, JUGAR_DE_NUEVO, REINTENTAR,
              SIGUIENTE_NIVEL, DIFICULTAD };

    std::vector<Boton> botones() const;
    void activar(int id);
    void irA(EstadoJuego e);
    void empezarNivel(int numero);
    void revisarFinNivel();
    EntradaJugador armarEntrada(bool primerPaso);
    void guardarProgreso() const;
    void cargarProgreso();
    bool teclaPulso(bool& pend, bool pedido);

    // dibujo de pantallas
    void dibujarNivelActual(Escena& e) const;
    void dibujarFondoMenu(Escena& e, double oscuridad) const;
    void dibujarMenu(Escena& e) const;
    void dibujarControles(Escena& e) const;
    void dibujarSeleccion(Escena& e) const;
    void dibujarPausa(Escena& e) const;
    void dibujarVictoria(Escena& e) const;           // Nivel 1 superado
    void dibujarFinal(Escena& e) const;              // Nivel 2 superado: fin del juego
    void dibujarDerrota(Escena& e) const;
    void dibujarBotones(Escena& e) const;
    void dibujarPersonajeTarjeta(Escena& e, const std::string& clave, double cx, double pies, double escala) const;
    void dibujarAvisoSonido(Escena& e) const;
    void sonar(Sonido s, double volumen = 1.0);
    void cambiarDificultad(int paso, bool circular);

    std::string raiz_, archivoProgreso_;
    std::string errorCarga_;                       // por qué no cargó el último nivel (se ve en el menú)
    Recursos rec_;
    GestorJuego gestor_;
    std::unique_ptr<Nivel> nivel_;                   // el nivel en juego (Nivel 1 o Nivel 2)
    EstadoJuego estado_ = EstadoJuego::MENU;
    bool salir_ = false;
    bool controles_ = false;              // pantalla «Cómo se juega» (desde el menú o la pausa)
    EstadoJuego origenControles_ = EstadoJuego::MENU;
    int foco_ = 0;                        // botón con el foco del teclado
    int eleccion_ = 0;                    // 0 = Cartman, 1 = Butters
    double tPantalla_ = 0.0;              // para animar menús
    double acumulador_ = 0.0;
    double retardoFinal_ = 0.0;           // pequeña pausa antes de mostrar victoria/derrota
    bool finPendiente_ = false;
    bool avisoDesbloqueo_ = false;
    ResultadoNivel ultimoResultado_;
    ResultadoNivel resultadoN1_;          // para el resumen final
    int puntajeN1_ = 0;

    // entrada de la partida
    bool izq_ = false, der_ = false, arr_ = false, abj_ = false, correr_ = false;
    double bufferSalto_ = 0.0;
    bool pedirInteractuar_ = false, pedirHabilidad_ = false, pedirLanzar_ = false;
    bool mouseAbajo_ = false;
    double mx_ = 640, my_ = 360;
    OpcionesVista op_;

    // sonido
    std::vector<EventoSonido> sonidos_;   // efectos de los menús (los del nivel los guarda el nivel)
    bool silencio_ = false;
    bool audioDisponible_ = true;
    double avisoSonido_ = 0.0;            // cartelito «Sonido apagado / activado» tras pulsar M
};
