#include "ProgresoSecreto.h"

namespace {
ModoEasterEgg g_modo = Const::MODO_EASTER_EGG_POR_DEFECTO == Const::MODO_EASTER_EGG_ORIGINAL
                           ? ModoEasterEgg::ORIGINAL_JUEGO_COMPLETO
                           : ModoEasterEgg::TEMPORAL_SOLO_NIVEL1;
const char* etiquetaModo(ModoEasterEgg m) { return m == ModoEasterEgg::ORIGINAL_JUEGO_COMPLETO ? "O" : "T"; }
}  // namespace

ModoEasterEgg ProgresoSecreto::modo() { return g_modo; }
void ProgresoSecreto::setModo(ModoEasterEgg m) { g_modo = m; }

double ProgresoSecreto::tiempoRecord(int nivel) {
    switch (nivel) {
        case 1: return Const::RECORD_NIVEL1_S;
        case 2: return Const::RECORD_NIVEL2_S;
        default: return 0.0;
    }
}

bool ProgresoSecreto::esTiempoRecord(int nivel, double t) {
    const double r = tiempoRecord(nivel);
    return r > 0.0 && t >= 0.0 && t <= r;
}

void ProgresoSecreto::iniciarPartida() {
    res_[0] = ResultadoNivel{};
    res_[1] = ResultadoNivel{};
}

const ResultadoNivel& ProgresoSecreto::resultadoActual(int nivel) const {
    static const ResultadoNivel vacio{};
    return (nivel == 1 || nivel == 2) ? res_[nivel - 1] : vacio;
}

ResultadoNivel ProgresoSecreto::registrarNivel(int nivel, bool completado, double tiempoEmpleado) {
    ResultadoNivel r;
    r.nivel = nivel;
    r.completado = completado;
    r.tiempoEmpleado = tiempoEmpleado;
    r.esRecord = completado && esTiempoRecord(nivel, tiempoEmpleado);
    if (nivel != 1 && nivel != 2) return r;

    res_[nivel - 1] = r;
    // Si se vuelve a jugar el Nivel 1 en la misma partida, el Nivel 2 anterior ya no vale.
    if (nivel == 1) res_[1] = ResultadoNivel{};

    if (g_modo == ModoEasterEgg::ORIGINAL_JUEGO_COMPLETO) {
        if (res_[0].esRecord && res_[1].esRecord) dictador_ = true;
    } else {   // TEMPORAL: solo importa el Nivel 1
        if (nivel == 1 && r.completado && (!Const::EASTER_EGG_TEMPORAL_EXIGE_RECORD || r.esRecord)) dictador_ = true;
    }
    return r;
}

std::vector<SkinPersonaje> ProgresoSecreto::skinsDisponibles(TipoPersonaje p) const {
    std::vector<SkinPersonaje> v{SkinPersonaje::NORMAL};
    if (p == TipoPersonaje::CARTMAN && dictador_) v.push_back(SkinPersonaje::DICTADOR);
    return v;
}

bool ProgresoSecreto::puedeUsar(TipoPersonaje p, SkinPersonaje s) const {
    for (auto x : skinsDisponibles(p))
        if (x == s) return true;
    return false;
}

// Formato: "dictador=1;modo=T". El desbloqueo guardado solo vale en el modo con el que se ganó: si se cambia
// la regla (temporal -> original), un archivo viejo no regala el atuendo.
std::string ProgresoSecreto::serializar() const {
    return std::string(dictador_ ? "dictador=1" : "dictador=0") + ";modo=" + etiquetaModo(g_modo);
}

ProgresoSecreto ProgresoSecreto::deserializar(const std::string& texto) {
    ProgresoSecreto p;
    p.dictador_ = texto.find("dictador=1") != std::string::npos;
    const auto pos = texto.find("modo=");
    if (p.dictador_ && pos != std::string::npos && texto.compare(pos + 5, 1, etiquetaModo(g_modo)) != 0)
        p.dictador_ = false;
    return p;
}
