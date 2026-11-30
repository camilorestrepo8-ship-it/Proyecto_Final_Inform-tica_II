#pragma once
// SONIDOS DEL JUGADOR — observa al jugador cuadro a cuadro y decide qué efectos tocan, sin que el Jugador sepa
// nada de audio: compara lo que ve con el cuadro anterior (contador de saltos y aterrizajes, paraguas abierto,
// armario, rasgos activos) y cuenta los píxeles caminados para los pasos. Lo usan los dos niveles.
#include <vector>
#include "../nucleo/Sonidos.h"
#include "../nucleo/Vector2D.h"

class Jugador;

class SonidosJugador {
public:
    // Toma una foto del jugador sin producir sonidos (al empezar el nivel o tras teletransportarlo).
    void reiniciar(const Jugador& j);
    // Agrega a 'salida' los efectos del cuadro.
    void observar(const Jugador& j, std::vector<EventoSonido>& salida);

    static constexpr double ZANCADA = 58.0;              // px caminados por cada paso que suena
    static constexpr double ZANCADA_ESCALERA = 46.0;
    static constexpr double ATERRIZAJE_VEL_MIN = 160.0;  // px/s: por debajo, el aterrizaje no suena
    static constexpr double SALTO_TELETRANSPORTE = 90.0; // px en un cuadro: no es caminar, es reaparecer

private:
    bool iniciado_ = false;
    int saltos_ = 0, aterrizajes_ = 0;
    bool paraguas_ = false, escondido_ = false, fortachon_ = false, berrinche_ = false, alterEgo_ = false;
    Vector2D pos_;
    double recorrido_ = 0.0;                             // px desde el último paso
};
