#pragma once
// =============================================================================================
// CONTROLADOR DEL JUGADOR SOBRE UN MAPA
// Convierte la entrada (EntradaJugador) en movimiento del Jugador sobre un MapaCuadricula: elige el piso que hay
// debajo, camina con fricción, salta, se agacha, trepa escaleras, cae por los bordes y resuelve las colisiones con
// los sólidos. Lo comparten los dos niveles (Nivel 1: sigilo en la casa · Nivel 2: huida por las calles).
// =============================================================================================
#include "EntradaJugador.h"
#include "Mapa.h"
#include "../entorno/PisoEncerado.h"
#include "../personajes/Jugador.h"

class ControladorJugador {
public:
    explicit ControladorJugador(const MapaCuadricula* mapa = nullptr) : mapa_(mapa) {}
    void setMapa(const MapaCuadricula* m) { mapa_ = m; escaleraActual_ = nullptr; }

    // Un cuadro de movimiento. «piso» (opcional) fija el μ según el tramo encerado.
    void avanzar(Jugador& j, const EntradaJugador& in, double dt, PisoEncerado* piso = nullptr);
    // Resuelve solo las colisiones (el Nivel lo usa tras mover al jugador por su cuenta, p. ej. sobre un toldo).
    void resolverColisiones(Jugador& j) const;
    bool puedeLevantarse(const Jugador& j) const;
    void olvidarEscalera() { escaleraActual_ = nullptr; }

private:
    void manejarEscalera(Jugador& j, const EntradaJugador& in);

    const MapaCuadricula* mapa_ = nullptr;
    const Colision* escaleraActual_ = nullptr;
};
