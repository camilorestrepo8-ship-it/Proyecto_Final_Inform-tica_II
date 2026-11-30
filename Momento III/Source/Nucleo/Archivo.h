#pragma once
// =============================================================================================
// RUTAS DE ARCHIVO CON TILDES Y Ñ (Windows)
// El juego guarda las rutas como std::string en UTF-8 (así llegan desde Qt con QString::toStdString). En Linux y macOS el
// sistema ya trabaja en UTF-8, pero en Windows std::ifstream(const char*) lee el texto con la página de códigos local
// (ANSI): una carpeta como «Informática» se vuelve «InformÃ¡tica» y el archivo «no existe».
// rutaArchivo() convierte la ruta UTF-8 a la forma nativa del sistema (UTF-16 en Windows) con std::filesystem::u8path;
// toda lectura o escritura de archivos del juego debe abrirse con ella.
// =============================================================================================
#include <filesystem>
#include <string>
#include <system_error>

inline std::filesystem::path rutaArchivo(const std::string& utf8) { return std::filesystem::u8path(utf8); }

inline bool existeArchivo(const std::string& utf8) {
    std::error_code ec;
    return std::filesystem::is_regular_file(rutaArchivo(utf8), ec);
}
