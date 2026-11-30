#pragma once
// =============================================================================================
// CAPA Qt — SONIDO. Reproduce lo que la Aplicación (sin Qt) pide en cada cuadro:
//   * efectos cortos (EventoSonido)  → QSoundEffect, archivos WAV de assets/sonidos (varias «voces» por efecto
//                                      para que dos disparos seguidos no se corten);
//   * bucles (alarma, reloj, gas…)   → QSoundEffect en bucle infinito; su volumen sube y baja suavemente;
//   * música (MP3)                   → QMediaPlayer (+ QAudioOutput en Qt 6), con fundido al cambiar de pista.
// Necesita el módulo Qt Multimedia. Si el proyecto se compila sin él (no se define ESPADA_CON_SONIDO) esta clase
// no hace nada y el juego funciona igual, en silencio.
// =============================================================================================
#include <array>
#include <vector>
#include "../gui/Recursos.h"
#include "../nucleo/Sonidos.h"

class QSoundEffect;
class QMediaPlayer;
class QAudioOutput;

class AudioQt {
public:
    explicit AudioQt(const Recursos& rec);
    ~AudioQt();
    AudioQt(const AudioQt&) = delete;
    AudioQt& operator=(const AudioQt&) = delete;

    static bool disponible();                                        // ¿se compiló con Qt Multimedia?
    void reproducir(const std::vector<EventoSonido>& efectos);       // efectos nuevos de este cuadro
    void aplicar(const EstadoAudio& estado, double dt);              // música y bucles (llamar cada cuadro)

private:
#ifdef ESPADA_CON_SONIDO
    void cargar();
    void ponerMusica(Musica m);
    void volumenMusica(double v);

    const Recursos& rec_;
    bool cargado_ = false;
    std::array<std::vector<QSoundEffect*>, N_SONIDOS> efectos_{};    // voces de cada efecto
    std::array<std::size_t, N_SONIDOS> turno_{};                      // voz que toca si todas están sonando
    std::array<QSoundEffect*, N_BUCLES> bucles_{};
    std::array<double, N_BUCLES> volBucle_{};                         // volumen actual (suavizado)
    QMediaPlayer* musica_ = nullptr;
    QAudioOutput* salida_ = nullptr;                                  // solo Qt 6
    Musica sonando_ = Musica::NINGUNA;
    double fundido_ = 0.0;                                            // 0..1: sube al empezar una pista, baja al cambiarla
    double volMusica_ = 1.0;                                          // volumen pedido (suavizado; baja en la pausa)
#else
    const Recursos& rec_;
#endif
};
