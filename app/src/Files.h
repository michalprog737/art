#pragma once
#include <QByteArray>
#include <QString>
// Pliki obok zdjęć czytają naraz miniatury, okno i zapis w tle. Windows nie pozwala podmienić ani usunąć pliku, który ktoś właśnie czyta,
// dlatego odczyt i podmiana wykluczają się nawzajem, a gdy plik trzyma inny program (np. antywirus), próbujemy jeszcze kilka razy.
namespace Files {
QByteArray get(const QString &path, qint64 max = -1); // puste: brak pliku albo błąd
bool put(const QString &path, const QByteArray &b);   // cały plik albo nic
bool drop(const QString &path);                       // brak pliku to też sukces
}
