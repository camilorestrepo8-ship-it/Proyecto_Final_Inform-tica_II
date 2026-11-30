// Punto de entrada de la versión con interfaz gráfica (Qt Widgets).
// Uso:  espada_de_bolivar [carpeta_assets]
// Si no se indica, busca «assets» junto al ejecutable o en las carpetas superiores.
#include <cstdio>
#include <exception>
#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QMessageBox>
#include <QString>
#include "VentanaJuego.h"

static QString buscarAssets(const QString& indicada) {
    auto valida = [](const QString& d) { return QFileInfo(d + "/json/nivel1_colisiones.json").exists(); };
    if (!indicada.isEmpty()) return valida(indicada) ? indicada : QString();
    const QString app = QCoreApplication::applicationDirPath();
    const QString candidatas[] = {app + "/assets", app + "/../assets", app + "/../../assets", QDir::currentPath() + "/assets",
                                  QDir::currentPath() + "/../assets"};
    for (const QString& c : candidatas)
        if (valida(c)) return QDir(c).absolutePath();
    return QString();
}

int main(int argc, char** argv) {
    QApplication qapp(argc, argv);
    try {                                           // última red: cualquier excepción que nadie atrapó se muestra y cierra limpio
        const QString raiz = buscarAssets(argc > 1 ? QString::fromLocal8Bit(argv[1]) : QString());
        if (raiz.isEmpty()) {
            QMessageBox::critical(nullptr, "La espada de Bolívar", "No encuentro la carpeta «assets».\nUso: espada_de_bolivar <carpeta_assets>");
            return 1;
        }
        const QString progreso = QDir::homePath() + "/.espada_de_bolivar_progreso.txt";     // guarda el desbloqueo del Easter egg
        Aplicacion app(raiz.toStdString(), progreso.toStdString());
        std::string error;
        if (!app.iniciar(&error)) {
            QMessageBox::critical(nullptr, "La espada de Bolívar", QString::fromUtf8(error.c_str()));
            return 1;
        }
        app.setAudioDisponible(AudioQt::disponible());
        if (!AudioQt::disponible())
            std::fprintf(stderr, "Aviso: compilado sin Qt Multimedia; el juego no tendrá sonido.\n");
        for (const std::string& f : app.recursos().sonidosFaltantes())
            std::fprintf(stderr, "Aviso: falta el sonido assets/sonidos/%s (ese sonido no sonará).\n", f.c_str());
        VentanaJuego ventana(&app);
        ventana.setWindowTitle("La espada de Bolívar — una aventura en South Park");
        ventana.show();
        return qapp.exec();
    } catch (const std::exception& ex) {
        QMessageBox::critical(nullptr, "La espada de Bolívar", QString("Error inesperado:\n") + QString::fromUtf8(ex.what()));
        return 2;
    }
}
