# Proyecto de Qt (qmake) — abrir con Qt Creator. Qt 5.15 o Qt 6 (módulo Widgets).
# La capa lógica (src/*) no usa Qt; solo src/qt/* depende de él.
QT       += core gui widgets

# Sonido: usa Qt Multimedia si está instalado (QSoundEffect para los efectos, QMediaPlayer para la música).
# Si falta, el juego se compila igual pero en silencio. En el instalador de Qt: «Qt Multimedia» (Qt 6) o viene
# incluido en Qt 5.15.
qtHaveModule(multimedia) {
    QT      += multimedia
    DEFINES += ESPADA_CON_SONIDO
} else {
    message("Qt Multimedia no está instalado: el juego se compila SIN sonido.")
}
CONFIG   += c++17
TEMPLATE  = app
TARGET    = espada_de_bolivar
INCLUDEPATH += src
# M_PI en MSVC y en MinGW con C++ estricto
DEFINES  += _USE_MATH_DEFINES

# Windows: ícono del .exe (y de la ventana). Compilar con Qt 6 (MinGW 11 o más nuevo) o con MSVC: el MinGW 8.1 que
# trae Qt 5.15 no tiene std::filesystem para Windows. Para armar la carpeta con el .exe: crear_exe_windows.bat
win32: RC_ICONS = icono.ico

SOURCES += $$files(src/*.cpp, true)
HEADERS += $$files(src/*.h, true)

# El simulador de línea de comandos y las pruebas tienen su propio main(): no se compilan aquí.
# Los recursos (assets/) se leen desde disco: ejecutar con «espada_de_bolivar <ruta>/assets» o dejar la carpeta junto al .exe.
