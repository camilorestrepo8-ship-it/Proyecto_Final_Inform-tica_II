#pragma once
// Dibuja el Nivel 2 (parallax, tramos de calle, objetos, soldados, Comandante, proyectiles y HUD) como una lista de
// comandos de dibujo (sin Qt). Solo LEE el estado del nivel.
#include "DibujoComun.h"
#include "../niveles/NivelHuida.h"

void dibujarNivel2(Escena& e, const NivelHuida& n, const Recursos& rec, const OpcionesVista& op);
