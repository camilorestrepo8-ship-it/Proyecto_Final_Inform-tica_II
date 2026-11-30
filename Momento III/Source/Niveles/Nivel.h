#pragma once
// NIVEL — clase base de los dos niveles del juego. Guarda lo común (número, reloj, cámara, jugador, enemigos,
// objetos, proyectiles, bus de ruidos, cola de sonidos) y define lo que la Aplicación necesita de cualquier nivel:
// actualizar un cuadro, saber si terminó y si se ganó, y qué debe sonar. La lógica de cada uno vive en su clase:
//   NivelInfiltracion (Nivel 1, sigilo, sala fija)  y  NivelHuida (Nivel 2, huida con scroll y parallax).
#include <algorithm>
#include <deque>
#include <list>
#include <memory>
#include <vector>
#include "Camara.h"
#include "EntradaJugador.h"
#include "Mapa.h"
#include "SonidosJugador.h"
#include "../entorno/ObjetoJuego.h"
#include "../entorno/Proyectil.h"
#include "../entorno/Vitrina.h"
#include "../nucleo/BusEventos.h"
#include "../nucleo/ProgresoSecreto.h"
#include "../nucleo/Sonidos.h"
#include "../nucleo/Temporizador.h"
#include "../personajes/Comandante.h"
#include "../personajes/Enemigo.h"
#include "../personajes/Jugador.h"

class Nivel {
public:
    Nivel(int numero, double duracionReloj, ModoVista modo, const Rectangulo& mundo)
        : numero_(numero), reloj(duracionReloj), camara(modo, mundo) {}
    virtual ~Nivel() = default;

    int getNumero() const { return numero_; }
    bool estaCompletado() const { return completado_; }
    void marcarCompletado() { completado_ = true; }

    // Tiempo empleado (incluye penalizaciones): es el que se compara con el récord del Easter egg.
    double tiempoEmpleado() const { return reloj.transcurrido(); }
    void penalizar(double seg) { reloj.penalizar(seg); }       // −20 s por captura (Nivel 1)
    ResultadoNivel resultado() const {
        return ResultadoNivel{numero_, completado_, reloj.transcurrido(),
                              completado_ && ProgresoSecreto::esTiempoRecord(numero_, reloj.transcurrido())};
    }

    Jugador* getJugador() const { return jugador.get(); }
    void setJugador(std::unique_ptr<Jugador> j) { jugador = std::move(j); }
    Temporizador& getReloj() { return reloj; }
    const Temporizador& getReloj() const { return reloj; }
    Camara& getCamara() { return camara; }
    const Camara& getCamara() const { return camara; }
    BusEventos& getBus() { return bus; }

    // ---- lo que todo nivel sabe hacer (lo usa la Aplicación sin saber de qué nivel se trata) ----
    virtual void actualizar(double dt, const EntradaJugador& in) = 0;   // un cuadro de juego (dt <= 1/60)
    virtual bool terminado() const = 0;                                  // ganó o perdió
    virtual bool esVictoria() const = 0;
    virtual double tiempoMundo() const = 0;                              // segundos de juego (anima el dibujo)
    virtual const std::deque<MensajeNivel>& mensajes() const = 0;        // avisos que se muestran en pantalla
    virtual void estadoAudio(EstadoAudio& a) const = 0;                  // música y bucles de este momento

    // ---- sonido: efectos que pasaron desde la última vez que se preguntó (la Aplicación los entrega a Qt) ----
    std::vector<EventoSonido> tomarSonidos() { std::vector<EventoSonido> r; r.swap(sonidos_); return r; }
    const std::vector<EventoSonido>& sonidosPendientes() const { return sonidos_; }
    static constexpr std::size_t MAX_SONIDOS_PENDIENTES = 96;            // si nadie los recoge (pruebas), no crece sin fin

protected:
    void sonar(Sonido s, double volumen = 1.0) {
        if (volumen <= 0.02) return;
        if (sonidos_.size() >= MAX_SONIDOS_PENDIENTES) sonidos_.erase(sonidos_.begin());
        sonidos_.push_back(EventoSonido{s, std::min(1.0, volumen)});
    }
    // Volumen 0..1 según lo lejos que está 'pos' de lo que muestra la cámara: 1 dentro de la pantalla y se apaga
    // del todo a 'alcance' px del borde. Así no se oye un guardia de otra sala ni un soldado que quedó atrás.
    double volumenPorDistancia(const Vector2D& pos, double alcance = 650.0) const {
        const Rectangulo v = camara.getVentana();
        const double dx = std::max({v.x - pos.x, 0.0, pos.x - v.derecha()});
        const double dy = std::max({v.y - pos.y, 0.0, pos.y - v.abajo()});
        return std::clamp(1.0 - std::sqrt(dx * dx + dy * dy) / alcance, 0.0, 1.0);
    }
    void sonarEn(Sonido s, const Vector2D& pos, double volumen = 1.0) { sonar(s, volumen * volumenPorDistancia(pos)); }
    // Saltos, aterrizajes, pasos, paraguas, armario y rasgos del jugador (ver SonidosJugador).
    void observarJugador() { if (jugador) sonidosJugador_.observar(*jugador, sonidos_); }

    int numero_;
    bool completado_ = false;
    std::unique_ptr<Jugador> jugador;
    std::list<std::unique_ptr<Enemigo>> enemigos;
    std::vector<std::unique_ptr<ObjetoJuego>> objetos;
    std::list<std::unique_ptr<Proyectil>> proyectiles;
    Temporizador reloj;
    Camara camara;
    BusEventos bus;
    std::vector<EventoSonido> sonidos_;
    SonidosJugador sonidosJugador_;
};

// Nivel 1 — Infiltración en la Quinta: ver NivelInfiltracion.h.
// Nivel 2 — Huida por las calles (scroll horizontal continuo, parallax, 5 plantillas de tramo): ver NivelHuida.h.
// Se incluyen aquí para que «#include "Nivel.h"» dé acceso a los dos.
#include "NivelInfiltracion.h"
#include "NivelHuida.h"
