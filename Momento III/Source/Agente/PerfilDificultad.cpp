#include "PerfilDificultad.h"
#include "AgenteInteligente.h"

PerfilDificultad PerfilDificultad::de(Dificultad d) {
    PerfilDificultad p;                       // valores por defecto = Normal
    p.nivel = d;
    if (d == Dificultad::FACIL) {
        // ven menos y más cerrado, oyen menos, se calman rápido, caen más veces en la piedra y aprenden despacio
        p.alcanceVision = 125.0;  p.anguloVisionGrados = 28.0;  p.umbralAuditivo = 0.12;
        p.umbralInvestigar = 40.0; p.umbralPerseguir = 80.0;   p.umbralAlarma = 95.0;
        p.tiempoMaxPersecucion = 4.5; p.umbralDesconfianza = 0.75; p.bajadaSospecha = 9.0;
        p.velPatrulla = 52.0;     p.velInvestigar = 78.0;      p.velPersecucion = 120.0; p.zonasDeBusqueda = 2;
        p.eta = 0.15;             p.factorOlvido = 0.04;
    } else if (d == Dificultad::DIFICIL) {
        // ven más lejos y más abierto, oyen casi todo, dan la alarma antes, desconfían pronto y aprenden rápido
        p.alcanceVision = 195.0;  p.anguloVisionGrados = 42.0;  p.umbralAuditivo = 0.03;
        p.umbralInvestigar = 22.0; p.umbralPerseguir = 60.0;   p.umbralAlarma = 82.0;
        p.tiempoMaxPersecucion = 2.0; p.umbralDesconfianza = 0.5; p.bajadaSospecha = 3.0;
        p.velPatrulla = 68.0;     p.velInvestigar = 105.0;     p.velPersecucion = 160.0; p.zonasDeBusqueda = 4;
        p.eta = 0.4;              p.factorOlvido = 0.01;
    }
    return p;
}

const char* PerfilDificultad::nombre(Dificultad d) {
    switch (d) {
        case Dificultad::FACIL: return "Fácil";
        case Dificultad::DIFICIL: return "Difícil";
        default: return "Normal";
    }
}

const char* PerfilDificultad::descripcion(Dificultad d) {
    switch (d) {
        case Dificultad::FACIL: return "Los guardias ven menos, se distraen más y aprenden despacio.";
        case Dificultad::DIFICIL: return "Los guardias ven más lejos, oyen todo y aprenden rápido tus trucos.";
        default: return "Los guardias del diseño original.";
    }
}

void PerfilDificultad::aplicar(AgenteInteligente& a) const {
    a.percepcion.alcanceVision = alcanceVision;
    a.percepcion.anguloVision = anguloVisionGrados * 3.14159265358979323846 / 180.0;
    a.percepcion.umbralAuditivo = umbralAuditivo;
    a.razonamiento.umbralInvestigar = umbralInvestigar;
    a.razonamiento.umbralPerseguir = umbralPerseguir;
    a.razonamiento.umbralAlarma = umbralAlarma;
    a.razonamiento.tiempoMaxPersecucion = tiempoMaxPersecucion;
    a.razonamiento.umbralDesconfianza = umbralDesconfianza;
    a.razonamiento.bajadaSospecha = bajadaSospecha;
    a.accion.velPatrulla = velPatrulla;
    a.accion.velInvestigar = velInvestigar;
    a.accion.velPersecucion = velPersecucion;
    a.accion.zonasDeBusqueda = zonasDeBusqueda;
    a.aprendizaje.eta = eta;
    a.aprendizaje.factorOlvido = factorOlvido;
}
