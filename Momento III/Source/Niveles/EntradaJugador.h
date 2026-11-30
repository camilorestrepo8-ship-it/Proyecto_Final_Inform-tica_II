#pragma once
// Lo que el jugador pide en cada cuadro (lo llena la interfaz a partir del teclado y el mouse) y los avisos que
// los niveles muestran en pantalla. Es común a los dos niveles.
#include <string>
#include "../nucleo/Vector2D.h"

struct EntradaJugador {
    double ejeX = 0.0;            // −1 izquierda … +1 derecha
    bool saltar = false;          // pulso (espacio)
    bool arriba = false;          // mantenido: subir escalera / entrar a una escalera / abrir el paraguas en el aire
    bool abajo = false;           // mantenido: bajar escalera / agacharse
    bool correr = false;          // mantenido (shift)
    bool interactuar = false;     // pulso (E): armario, puerta con llave, vitrina
    bool habilidad = false;       // pulso (Q): papas de Cartman / capa de aluminio de Butters
    bool apuntando = false;       // mantenido: botón izquierdo del mouse (carga el lanzamiento)
    bool lanzar = false;          // pulso: se soltó el botón → lanza
    Vector2D mundoMouse;          // posición del mouse en coordenadas del MUNDO
};

struct MensajeNivel { std::string texto; double restante = 0.0; };
