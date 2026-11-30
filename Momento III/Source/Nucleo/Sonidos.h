#pragma once
// =============================================================================================
// SONIDOS (sin Qt): el catálogo de efectos, bucles y música del juego, y las dos estructuras con las que la lógica
// le cuenta a la capa Qt qué debe sonar:
//   * EventoSonido  — un efecto corto que suena una vez (salto, disparo, vidrio roto…). Los niveles y la
//                     Aplicación los encolan; la capa Qt los recoge cada cuadro con Aplicacion::tomarSonidos().
//   * EstadoAudio   — lo que debe sonar de forma continua en este momento: la música y el volumen de cada bucle
//                     (alarma, reloj, gas, mecha, marcha). La capa Qt lo aplica cada cuadro.
// Así la lógica decide CUÁNDO suena algo y Qt solo sabe CÓMO reproducirlo (QSoundEffect / QMediaPlayer).
// Los archivos están en assets/sonidos/ (ver tools/procesar_sonidos.py).
// =============================================================================================
#include <array>
#include <cstddef>

enum class Sonido {
    // jugador
    SALTO, ATERRIZAJE, PASOS, GOLPE_JUGADOR, SPLASH, RECOGER, LANZAR, PARAGUAS,
    CARTMAN_COME, CARTMAN_RABIETA, BUTTERS_GRITO,
    // menús
    MENU_MOVER, MENU_ACEPTAR, PAUSA, DESBLOQUEO,
    // Nivel 1
    PIEDRA_REBOTE, VIDRIO_GOLPE, VIDRIO_ROTO, PUERTA_LLAVE, ARMARIO, GUARDIA_SOSPECHA, GUARDIA_ALERTA, CAPTURA,
    // Nivel 2
    DISPARO, LATA_REBOTE, EXPLOSION, TOLDO_REBOTE, BARRICADA, PISOTON, COMANDANTE_ORDENA, COMANDANTE_VENCIDO,
    ESPADA_CAE, CARRO_ARRANCA,
    CANTIDAD
};

// Sonidos que se repiten mientras algo dura; el nivel dice su volumen en cada cuadro (0 = callado).
enum class Bucle { ALARMA, RELOJ, GAS, MECHA, MARCHA, CANTIDAD };

enum class Musica { NINGUNA, MENU, NIVEL1, ALARMA, NIVEL2, COMANDANTE, VICTORIA, DERROTA };

constexpr std::size_t N_SONIDOS = static_cast<std::size_t>(Sonido::CANTIDAD);
constexpr std::size_t N_BUCLES = static_cast<std::size_t>(Bucle::CANTIDAD);

struct EventoSonido {
    Sonido id = Sonido::MENU_MOVER;
    double volumen = 1.0;               // 0..1, se multiplica por el volumen base del catálogo
};

struct EstadoAudio {
    Musica musica = Musica::NINGUNA;
    double volumenMusica = 1.0;          // 0..1 (en la pausa baja)
    std::array<double, N_BUCLES> bucles{};   // 0..1 por bucle
    bool silencio = false;               // tecla M

    double& bucle(Bucle b) { return bucles[static_cast<std::size_t>(b)]; }
    double bucle(Bucle b) const { return bucles[static_cast<std::size_t>(b)]; }
};

namespace sonidos {
// Ruta relativa a assets/sonidos (p. ej. «jugador/salto.wav»).
const char* archivo(Sonido s);
const char* archivo(Bucle b);
const char* archivo(Musica m);           // nullptr para NINGUNA
// Nombre corto para mensajes y pruebas («salto», «alarma», «musica_menu»).
const char* nombre(Sonido s);
const char* nombre(Bucle b);
// Volumen base de cada archivo (los archivos ya vienen igualados; esto los equilibra entre sí).
double volumenBase(Sonido s);
double volumenBase(Bucle b);
double volumenBase(Musica m);
// Cuántas copias del mismo efecto pueden sonar a la vez (disparos y pasos se encadenan).
int voces(Sonido s);
// La música de victoria y derrota suena una sola vez; el resto se repite.
bool musicaEnBucle(Musica m);
}  // namespace sonidos
