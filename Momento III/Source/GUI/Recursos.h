#pragma once
// Manifiesto de imágenes del juego (sin Qt). Traduce un nombre lógico («cartman», «llave», «fondo1») a la ruta del
// archivo y, para las hojas de sprites, a su descripción (tamaño de cuadro, animaciones). La capa Qt carga los
// QPixmap con rutaImagen().
#include <map>
#include <string>
#include <vector>

struct Animacion { int fila = 0; int frames = 1; double fps = 8.0; };

struct HojaSprites {
    std::string clave;
    int anchoCuadro = 128, altoCuadro = 128, columnas = 6;
    double piesX = 64.0, piesY = 122.0;                 // punto de los pies dentro del cuadro
    std::map<std::string, Animacion> anims;
    bool tiene(const std::string& n) const { return anims.count(n) > 0; }
};

class Recursos {
public:
    // raiz = carpeta «assets». Devuelve false (y llena 'error') si falta algo esencial.
    bool cargar(const std::string& raiz, std::string* error = nullptr);

    const std::string& getRaiz() const { return raiz_; }
    std::string rutaImagen(const std::string& clave) const;                 // "" si no existe
    const HojaSprites* hoja(const std::string& clave) const;                // nullptr si no es una hoja
    std::string rutaJsonNivel1() const { return raiz_ + "/json/nivel1_colisiones.json"; }
    std::string rutaJsonNivel2() const { return raiz_ + "/json/nivel2_colisiones.json"; }
    // Sonidos (assets/sonidos/…). Devuelve "" si el archivo no está: ese sonido simplemente no suena.
    std::string rutaSonido(const char* relativa) const;
    std::vector<std::string> sonidosFaltantes() const;      // para el aviso de la consola y las pruebas
    const std::map<std::string, std::string>& imagenes() const { return imagenes_; }

private:
    void cargarTodo(const std::string& raiz);          // lanza ErrorArchivo / ErrorFormato
    std::string raiz_;
    std::map<std::string, std::string> imagenes_;          // clave → ruta absoluta
    std::map<std::string, HojaSprites> hojas_;
};
