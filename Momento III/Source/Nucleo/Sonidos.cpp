#include "Sonidos.h"

namespace {
struct DatoSonido { const char* archivo; const char* nombre; double volumen; int voces; };

// Mismo orden que enum class Sonido.
const DatoSonido SONIDOS[N_SONIDOS] = {
    {"jugador/salto.wav", "salto", 0.45, 2},
    {"jugador/aterrizaje.wav", "aterrizaje", 0.50, 2},
    {"jugador/pasos.wav", "pasos", 0.35, 3},
    {"jugador/golpe_jugador.wav", "golpe_jugador", 0.80, 2},
    {"jugador/splash.wav", "splash", 0.80, 1},
    {"jugador/recoger.wav", "recoger", 0.60, 2},
    {"jugador/lanzar.wav", "lanzar", 0.55, 2},
    {"jugador/paraguas.wav", "paraguas", 0.60, 1},
    {"jugador/cartman_come.wav", "cartman_come", 0.80, 1},
    {"jugador/cartman_rabieta.wav", "cartman_rabieta", 0.85, 1},
    {"jugador/butters_grito.wav", "butters_grito", 0.85, 1},
    {"menus/menu_mover.wav", "menu_mover", 0.45, 2},
    {"menus/menu_aceptar.wav", "menu_aceptar", 0.60, 1},
    {"menus/pausa.wav", "pausa", 0.60, 1},
    {"menus/desbloqueo.wav", "desbloqueo", 0.90, 1},
    {"nivel_1/piedra_rebote.wav", "piedra_rebote", 0.60, 3},
    {"nivel_1/vidrio_golpe.wav", "vidrio_golpe", 0.75, 1},
    {"nivel_1/vidrio_roto.wav", "vidrio_roto", 0.90, 1},
    {"nivel_1/puerta_llave.wav", "puerta_llave", 0.70, 1},
    {"nivel_1/armario.wav", "armario", 0.60, 1},
    {"nivel_1/guardia_sospecha.wav", "guardia_sospecha", 0.75, 1},
    {"nivel_1/guardia_alerta.wav", "guardia_alerta", 0.85, 1},
    {"nivel_1/captura.wav", "captura", 0.85, 1},
    {"nivel_2/disparo.wav", "disparo", 0.55, 4},
    {"nivel_2/lata_rebote.wav", "lata_rebote", 0.50, 3},
    {"nivel_2/explosion.wav", "explosion", 0.90, 2},
    {"nivel_2/toldo_rebote.wav", "toldo_rebote", 0.60, 1},
    {"nivel_2/barricada.wav", "barricada", 0.80, 1},
    {"nivel_2/pisoton.wav", "pisoton", 0.80, 2},
    {"nivel_2/comandante_ordena.wav", "comandante_ordena", 0.90, 1},
    {"nivel_2/comandante_vencido.wav", "comandante_vencido", 0.90, 1},
    {"nivel_2/espada_cae.wav", "espada_cae", 0.70, 1},
    {"nivel_2/carro_arranca.wav", "carro_arranca", 0.85, 1},
};

// Mismo orden que enum class Bucle.
const DatoSonido BUCLES[N_BUCLES] = {
    {"nivel_1/alarma.wav", "alarma", 0.35, 1},
    {"nivel_1/reloj_tic.wav", "reloj_tic", 0.50, 1},
    {"nivel_2/gas.wav", "gas", 0.45, 1},
    {"nivel_2/granada_mecha.wav", "granada_mecha", 0.50, 1},
    {"nivel_2/marcha_soldados.wav", "marcha_soldados", 0.60, 1},
};

std::size_t i(Sonido s) { return static_cast<std::size_t>(s); }
std::size_t i(Bucle b) { return static_cast<std::size_t>(b); }
}  // namespace

namespace sonidos {
const char* archivo(Sonido s) { return i(s) < N_SONIDOS ? SONIDOS[i(s)].archivo : ""; }
const char* archivo(Bucle b) { return i(b) < N_BUCLES ? BUCLES[i(b)].archivo : ""; }
const char* nombre(Sonido s) { return i(s) < N_SONIDOS ? SONIDOS[i(s)].nombre : "?"; }
const char* nombre(Bucle b) { return i(b) < N_BUCLES ? BUCLES[i(b)].nombre : "?"; }
double volumenBase(Sonido s) { return i(s) < N_SONIDOS ? SONIDOS[i(s)].volumen : 0.0; }
double volumenBase(Bucle b) { return i(b) < N_BUCLES ? BUCLES[i(b)].volumen : 0.0; }
int voces(Sonido s) { return i(s) < N_SONIDOS ? SONIDOS[i(s)].voces : 1; }

const char* archivo(Musica m) {
    switch (m) {
        case Musica::MENU: return "musica/musica_menu.mp3";
        case Musica::NIVEL1: return "musica/musica_nivel1.mp3";
        case Musica::ALARMA: return "musica/musica_alarma.mp3";
        case Musica::NIVEL2: return "musica/musica_nivel2.mp3";
        case Musica::COMANDANTE: return "musica/musica_comandante.mp3";
        case Musica::VICTORIA: return "musica/musica_victoria.mp3";
        case Musica::DERROTA: return "musica/musica_derrota.mp3";
        default: return nullptr;
    }
}

double volumenBase(Musica m) {
    switch (m) {
        case Musica::MENU: return 0.55;
        case Musica::VICTORIA: case Musica::DERROTA: return 0.65;
        case Musica::COMANDANTE: return 0.55;
        case Musica::NINGUNA: return 0.0;
        default: return 0.50;
    }
}

bool musicaEnBucle(Musica m) { return m != Musica::VICTORIA && m != Musica::DERROTA; }
}  // namespace sonidos
