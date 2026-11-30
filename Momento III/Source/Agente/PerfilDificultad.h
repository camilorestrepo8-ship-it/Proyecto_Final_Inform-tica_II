#pragma once
// =============================================================================================
// PERFIL DE DIFICULTAD (Nivel 1)
//
// La dificultad no recorta el tiempo ni agrega objetos: cambia CÓMO PIENSAN los guardias. Cada perfil ajusta las
// cuatro partes del agente inteligente:
//   · Percepción    — qué tan lejos y qué tan abierto ven, y desde qué volumen oyen.
//   · Razonamiento  — qué tan rápido se ponen sospechosos, cuándo persiguen y cuándo dan la alarma, y qué tan
//                     fácil caen en el truco de la piedra.
//   · Acción        — qué tan rápido patrullan, investigan y persiguen, y cuántos lugares revisan al buscar.
//   · Aprendizaje   — qué tan rápido aprenden que las piedras son trampas y qué tan rápido olvidan.
// «Normal» deja exactamente los valores del diseño (documento «Agente_inteligente»).
// =============================================================================================

class AgenteInteligente;

enum class Dificultad { FACIL, NORMAL, DIFICIL };

class PerfilDificultad {
public:
    static PerfilDificultad de(Dificultad d);
    static const char* nombre(Dificultad d);            // «Fácil», «Normal», «Difícil»
    static const char* descripcion(Dificultad d);       // una frase para la pantalla de selección

    // Ajusta los cuatro módulos de un guardia (se llama al crearlo y si cambia la dificultad).
    void aplicar(AgenteInteligente& agente) const;

    Dificultad nivel = Dificultad::NORMAL;
    // percepción
    double alcanceVision = 160.0;            // px
    double anguloVisionGrados = 35.0;        // hacia arriba y hacia abajo de donde mira
    double umbralAuditivo = 0.05;            // intensidad mínima que oye
    // razonamiento
    double umbralInvestigar = 30.0;          // sospecha (0..100) para ir a mirar
    double umbralPerseguir = 70.0;
    double umbralAlarma = 90.0;
    double tiempoMaxPersecucion = 3.0;       // s persiguiendo antes de dar la alarma
    double umbralDesconfianza = 0.6;         // si P(distracción) supera esto, ignora las piedras
    double bajadaSospecha = 5.0;             // puntos/s que baja la sospecha cuando no pasa nada
    // acción
    double velPatrulla = 60.0;               // px/s
    double velInvestigar = 90.0;
    double velPersecucion = 140.0;
    int zonasDeBusqueda = 3;
    // aprendizaje
    double eta = 0.25;                       // P_nueva = P + η·(resultado − P)
    double factorOlvido = 0.02;              // enfriamiento del mapa de calor por segundo
};
