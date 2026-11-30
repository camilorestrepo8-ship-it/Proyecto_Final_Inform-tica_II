#pragma once
// Elige el cuadro de una hoja de sprites según la animación y el tiempo (sin Qt).
#include <cmath>
#include <string>
#include "Recursos.h"

struct CeldaSprite { double sx = 0, sy = 0, sw = 128, sh = 128; int frame = 0; };

// bucle=false: se queda en el último cuadro al terminar.
inline CeldaSprite celdaDe(const HojaSprites& h, const std::string& anim, double tiempo, bool bucle = true) {
    CeldaSprite c;
    c.sw = h.anchoCuadro; c.sh = h.altoCuadro;
    auto it = h.anims.find(anim);
    if (it == h.anims.end()) it = h.anims.find("idle");
    if (it == h.anims.end()) return c;
    const Animacion& a = it->second;
    int f = static_cast<int>(std::floor(tiempo * a.fps));
    if (a.frames <= 1) f = 0;
    else if (bucle) f = ((f % a.frames) + a.frames) % a.frames;
    else f = f < 0 ? 0 : (f >= a.frames ? a.frames - 1 : f);
    c.frame = f;
    c.sx = (f % h.columnas) * h.anchoCuadro;
    c.sy = a.fila * h.altoCuadro;
    return c;
}
