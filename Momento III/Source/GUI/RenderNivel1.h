#pragma once
// Dibuja el Nivel 1 (mundo + HUD) como una lista de comandos de dibujo (sin Qt). Solo LEE el estado del nivel.
#include <string>
#include "DibujoComun.h"
#include "../niveles/NivelInfiltracion.h"

void dibujarNivel1(Escena& e, const NivelInfiltracion& n, const Recursos& rec, const OpcionesVista& op);

