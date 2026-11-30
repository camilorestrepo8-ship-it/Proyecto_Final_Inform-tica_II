#pragma once
// Constantes del juego. Todo es AJUSTABLE: los valores marcados con (*) no vienen del informe
// y son supuestos de diseño que se calibrarán probando el juego.
//
// Unidades: píxeles (px), segundos (s). Escala: 100 px = 1 m  =>  g = 9,8 m/s² = 980 px/s².
namespace Const {

// ---- Mundo --------------------------------------------------------------
constexpr double PX_POR_METRO   = 100.0;
constexpr double GRAVEDAD_MS2   = 9.8;
constexpr double G              = GRAVEDAD_MS2 * PX_POR_METRO;   // 980 px/s²
constexpr int    TAM_TILE       = 40;
constexpr int    ANCHO_VENTANA  = 1280;
constexpr int    ALTO_VENTANA   = 720;

// ---- Fricción (informe, Nivel 1 d) -------------------------------------
constexpr double MU_NORMAL      = 0.6;
constexpr double MU_ENCERADO    = 0.08;

// ---- Nivel 1 ------------------------------------------------------------
constexpr double DURACION_NIVEL1       = 240.0;   // 4 minutos de juego
constexpr double DURACION_ALARMA       = 30.0;
constexpr double PENALIZACION_CAPTURA  = 20.0;
constexpr int    CAPTURAS_MAX          = 3;
constexpr double RELOJ_TIC_S           = 30.0;    // el tic-tac del reloj suena en los últimos 30 s

// ---- Movimiento del jugador (*) ----------------------------------------
constexpr double FACTOR_CORRER         = 1.6;     // (*)
constexpr double FACTOR_AGACHADO       = 0.5;     // (*)
constexpr double ACEL_AIRE             = 900.0;   // (*) px/s²
constexpr double VEL_ESCALERA          = 120.0;   // (*) px/s
constexpr double FACTOR_ALTO_AGACHADO  = 0.6;     // (*)
constexpr double VEL_MINIMA_RUIDO      = 5.0;     // (*) por debajo de esto no hace ruido de pasos
constexpr double RUIDO_CORRER          = 2.0;     // informe: "correr hace el doble"
constexpr double RUIDO_AGACHADO         = 0.4;    // (*) "agacharse hace mucho menos ruido"
constexpr double VEL_CAIDA_RUIDOSA     = 450.0;   // (*) caída más rápida que esto emite ruido
constexpr double COEF_PARAGUAS_B       = 6.0;     // (*) coeficiente de arrastre del paraguas

// ---- Rasgos (informe, sección 2) ---------------------------------------
constexpr double GLOTON_DURACION       = 10.0;
constexpr double GLOTON_FUERZA         = 2.0;
constexpr double GLOTON_VELOCIDAD      = 0.7;
constexpr double GLOTON_RUIDO          = 1.5;

constexpr double BERRINCHE_DURACION    = 6.0;
constexpr double BERRINCHE_VELOCIDAD   = 1.25;
constexpr double BERRINCHE_MU          = 0.5;
constexpr double BERRINCHE_SALTO       = 1.15;    // informe: "salta más alto"
constexpr double RABIA_MAX             = 100.0;
constexpr double RABIA_POR_GOLPE       = 35.0;    // (*)
constexpr double RABIA_POR_SER_VISTO   = 20.0;    // (*)
constexpr double RABIA_POR_SALTO_FALLIDO = 15.0;  // (*)
constexpr double RABIA_ENFRIAMIENTO    = 5.0;     // (*) puntos/s

constexpr double ALTER_EGO_DURACION    = 8.0;
constexpr double ALTER_EGO_ALCANCE     = 1.5;
constexpr double ALTER_EGO_ATURDIR     = 2.0;
constexpr double ALTER_EGO_RADIO_GRITO = 200.0;   // (*)

constexpr double NERVIOS_MAX           = 100.0;
constexpr double NERVIOS_CALMA         = 15.0;    // (*) puntos/s que se calma
constexpr double RADIO_PANICO          = 200.0;   // (*)
constexpr double TEMBLOR_AMPLITUD_MAX  = 0.35;    // (*) rad de error de puntería con nervios = 100
constexpr double TEMBLOR_GAMMA         = 3.0;     // (*) 1/s
constexpr double TEMBLOR_OMEGA         = 28.0;    // (*) rad/s

// ---- Objetos (*) --------------------------------------------------------
constexpr double VITRINA_RESISTENCIA   = 3.0;     // Butters (fuerza 1) = 3 golpes; Cartman glotón (3) = 1
constexpr double GAS_DURACION          = 3.0;     // informe: 3 s
constexpr double GAS_FACTOR_VELOCIDAD  = 0.5;     // (*)
constexpr double GRANADA_ATURDIMIENTO  = 1.5;     // (*)

// ---- Easter egg: tiempos récord (*) ------------------------------------
// Tiempo EMPLEADO (incluye penalizaciones) por debajo del cual el nivel cuenta como "récord".
constexpr double RECORD_NIVEL1_S       = 120.0;   // la mitad del reloj de 4 min
constexpr double RECORD_NIVEL2_S       = 60.0;    // el bot (tools/bot_nivel2) lo logra con los dos personajes


// ---- Easter egg: regla de desbloqueo (INTERRUPTOR ÚNICO) ----------------------------------
// ORIGINAL (versión final, la ACTIVA): Nivel 1 Y Nivel 2 completados, cada uno en tiempo récord
//   (≤ RECORD_NIVEL1_S y ≤ RECORD_NIVEL2_S), en la misma partida.
// TEMPORAL (solo se usó en el avance del 60 %, cuando no existía el Nivel 2): bastaba con COMPLETAR el Nivel 1.
//   Si EASTER_EGG_TEMPORAL_EXIGE_RECORD = true, además el Nivel 1 debía terminarse en tiempo récord.
// Se conserva por si se quiere probar el atuendo rápido: cambiar el interruptor a MODO_EASTER_EGG_TEMPORAL.
constexpr int  MODO_EASTER_EGG_TEMPORAL = 0;
constexpr int  MODO_EASTER_EGG_ORIGINAL = 1;
constexpr int  MODO_EASTER_EGG_POR_DEFECTO = MODO_EASTER_EGG_ORIGINAL;     // <<< INTERRUPTOR
constexpr bool EASTER_EGG_TEMPORAL_EXIGE_RECORD = false;

// ---- Nivel 1 jugable (*) ------------------------------------------------------------------
constexpr double INVULNERABILIDAD_TRAS_CAPTURA = 2.5;   // (*) s sin que los guardias te vean tras reaparecer
constexpr double CARGA_LANZAMIENTO_S   = 1.0;           // (*) s manteniendo el botón para el lanzamiento máximo
constexpr double ALCANCE_INTERACCION   = 70.0;          // (*) px para usar armarios, puertas y vitrina
constexpr int    PUNTOS_BASE           = 1000;          // (*) puntaje de la espada
constexpr int    PUNTOS_POR_SEGUNDO    = 10;            // (*) por cada segundo que sobra
constexpr int    PUNTOS_SIN_ALARMA     = 500;           // (*) nadie dio la alarma
constexpr int    PUNTOS_POR_PAPAS      = 150;           // (*) por cada bolsa recogida
constexpr int    PUNTOS_TODAS_PAPAS    = 300;           // (*) bonus por recoger todas

// ---- Nivel 2 jugable: huida por las calles (*) --------------------------------------------
constexpr double N2_ANCHO              = 6400.0;        // 5 tramos de 1280 px
constexpr double N2_CALLE_Y            = 600.0;         // la calle está en y = 600 en todas las plantillas
constexpr double N2_SPAWN_X            = 120.0;
constexpr double N2_FRENTE_INICIAL     = -380.0;        // x del frente de soldados al empezar (detrás de la pantalla)
constexpr double N2_FRENTE_VEL_INICIAL = 45.0;          // px/s
constexpr double N2_FRENTE_ACELERACION = 0.8;           // px/s²: la fila avanza «cada vez más rápido»
constexpr double N2_FRENTE_VEL_MAX     = 140.0;         // px/s (Cartman camina a 150: si no se detiene, no lo alcanzan)
constexpr double N2_FRENTE_RETRASO_MAX = 600.0;         // px: el frente nunca va más atrás que esto del borde izquierdo
constexpr double N2_ARENA_X            = 5200.0;        // entrada a la plazoleta del Comandante (el frente se detiene ahí)
constexpr double N2_SEGURO_CADA_S      = 1.0;           // s de pie y sin golpes para guardar un «punto seguro»
constexpr double N2_FRENTE_CONTACTO    = 34.0;          // px por delante del frente donde alcanza al jugador
constexpr double N2_VENTANA_ATRAS      = 40.0;          // el jugador no puede salirse de la pantalla por la izquierda
constexpr double N2_INVULNERABILIDAD   = 1.2;           // s sin recibir otro impacto
constexpr double N2_INVULNERABLE_TRAS_PERDER_ESPADA = 2.5;
constexpr double N2_ALCANCE_GAS        = 900.0;         // px: hasta aquí un soldado lanza latas
constexpr double N2_CADENCIA_BALA      = 0.5;           // disparos/s de un soldado
constexpr double N2_CADENCIA_GAS       = 0.28;          // latas/s
constexpr double N2_COMANDANTE_ACTIVA  = 1000.0;        // px: el Comandante empieza a lanzar granadas desde esta distancia
constexpr double N2_COMANDANTE_PATRULLA_MIN = 5480.0;   // px: el Comandante camina despacio entre estos dos x
constexpr double N2_COMANDANTE_PATRULLA_MAX = 5800.0;
constexpr double N2_COMANDANTE_VEL     = 45.0;          // px/s
// Toldos (trampolín masa–resorte). El JSON trae k = 1800, b = 40 como valores de referencia; se escalan al modelo del juego.
constexpr double TOLDO_K_JSON_REF      = 1800.0;
constexpr double TOLDO_B_JSON_REF      = 40.0;
constexpr double TOLDO_K_JUEGO         = 326.0;
constexpr double TOLDO_B_JUEGO         = 3.0;
constexpr double TOLDO_VEL_MIN_REBOTE  = 120.0;         // px/s: una caída más suave no activa el resorte
constexpr double TOLDO_VEL_SALIDA_MAX  = 880.0;         // px/s: tope del rebote (≈ 395 px de altura)
// Pisotón al Comandante: solo vale si cae desde bastante alto (rebotando en un toldo), no con un salto normal.
constexpr double PISOTON_ALTURA_MIN    = 235.0;         // px sobre la calle que debe alcanzar antes de caerle encima
constexpr double COMANDANTE_INVULNERABLE_S = 1.6;       // s sin poder recibir otro pisotón
constexpr double PISOTON_REBOTE_VEL    = 520.0;         // px/s hacia arriba tras pisarlo
constexpr double COMANDANTE_RAPIDO_S   = 25.0;          // vencerlo en menos de esto desde que empieza la pelea da bonus
// Puntaje del Nivel 2
constexpr int    N2_PUNTOS_BASE        = 1000;
constexpr int    N2_PUNTOS_POR_SEGUNDO = 10;            // por cada segundo por debajo de N2_TIEMPO_REFERENCIA_S
constexpr double N2_TIEMPO_REFERENCIA_S = 120.0;
constexpr int    N2_PUNTOS_ESPADA      = 500;           // no soltar nunca la espada
constexpr int    N2_PUNTOS_PAPAS       = 150;           // por cada bolsa recogida en el camino
constexpr int    N2_PUNTOS_COMANDANTE  = 500;           // vencer al Comandante
constexpr int    N2_PUNTOS_COMANDANTE_RAPIDO = 300;     // …y hacerlo rápido

}  // namespace Const
