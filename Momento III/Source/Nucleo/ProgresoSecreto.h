#pragma once
#include <string>
#include <vector>
#include "Constantes.h"
#include "Tipos.h"

// ---------------------------------------------------------------------------------------------
// EASTER EGG: Cartman dictador (atuendo secreto).
//
// REGLA ORIGINAL (ModoEasterEgg::ORIGINAL_JUEGO_COMPLETO): se desbloquea SI Y SOLO SI en la misma partida
// se completa el Nivel 1 en tiempo récord Y el Nivel 2 en tiempo récord. Completar un nivel sin récord,
// perder, o hacer récord en uno solo NO lo desbloquea.
// Es la regla ACTIVA en la versión final.
// REGLA TEMPORAL (ModoEasterEgg::TEMPORAL_SOLO_NIVEL1, la que se usó en el avance del 60 %, cuando solo existía el
// Nivel 1): bastaba con completar el Nivel 1 (opcionalmente en tiempo récord: Const::EASTER_EGG_TEMPORAL_EXIGE_RECORD).
// El modo se cambia en UN solo lugar: Const::MODO_EASTER_EGG_POR_DEFECTO (nucleo/Constantes.h). Es secreto: skinsDisponibles() solo lista el atuendo cuando está desbloqueado,
// así la interfaz no puede mostrarlo por accidente antes de tiempo.
//
// "Tiempo récord" = tiempo EMPLEADO en el nivel (incluye penalizaciones, p. ej. los 20 s por captura)
// menor o igual a Const::RECORD_NIVEL1_S / RECORD_NIVEL2_S (valores ajustables).
// ---------------------------------------------------------------------------------------------
enum class ModoEasterEgg { TEMPORAL_SOLO_NIVEL1, ORIGINAL_JUEGO_COMPLETO };

struct ResultadoNivel {
    int nivel = 0;                 // 1 o 2
    bool completado = false;
    double tiempoEmpleado = 0.0;   // segundos
    bool esRecord = false;         // completado Y tiempo <= récord
};

class ProgresoSecreto {
public:
    static ModoEasterEgg modo();                                   // regla activa (por defecto: Const::MODO_EASTER_EGG_POR_DEFECTO)
    static void setModo(ModoEasterEgg m);                          // las pruebas y el modo final la cambian aquí
    static double tiempoRecord(int nivel);                         // 0 si el nivel no existe
    static bool esTiempoRecord(int nivel, double tiempoEmpleado);

    // Empieza una partida nueva (borra los resultados de la corrida actual).
    // NO borra el desbloqueo: una vez conseguido, el atuendo queda.
    void iniciarPartida();

    // Se llama al terminar un nivel (ganado o perdido). Devuelve el resultado evaluado.
    ResultadoNivel registrarNivel(int nivel, bool completado, double tiempoEmpleado);

    bool dictadorDesbloqueado() const { return dictador_; }
    const ResultadoNivel& resultadoActual(int nivel) const;

    // Atuendos que puede elegir/usar ese personaje. Solo Cartman puede tener DICTADOR.
    std::vector<SkinPersonaje> skinsDisponibles(TipoPersonaje p) const;
    bool puedeUsar(TipoPersonaje p, SkinPersonaje s) const;

    // Persistencia mínima (la Aplicación la guarda en ~/.espada_de_bolivar_progreso.txt): "dictador=1;modo=O".
    std::string serializar() const;
    static ProgresoSecreto deserializar(const std::string& texto);

private:
    ResultadoNivel res_[2];
    bool dictador_ = false;
};
