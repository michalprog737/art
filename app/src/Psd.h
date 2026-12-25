#pragma once
#include "Retouch.h"
#include "RawImage.h"
// Zapis PSD (16 bitów, warstwy). Dopasowania są natywne, więc w Photoshopie dalej można je zmieniać.
namespace Psd {
QString write(const RawImage &im, const Edit &e, const QString &path, const Prepared *prep, const QByteArray &exif); // pusty = sukces
float splineError(const Layer::Curve &c);         // największa różnica po takim odtworzeniu
Layer::Curve splinePoints(const Layer::Curve &c);  // najwyżej 16 punktów, z których krzywa Photoshopa odtwarza naszą
float splineAt(const Layer::Curve &c, float x);    // krzywa Photoshopa: naturalny splajn sześcienny
}
