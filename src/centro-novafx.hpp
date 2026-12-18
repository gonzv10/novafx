/*
NovaFX
Copyright (C) 2026 NovaFX Pack contributors
SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QDialog>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QVector>

class QCheckBox;
class QEvent;
class QFrame;
class QGridLayout;
class QLabel;
class QLineEdit;
class QProcess;
class QPushButton;

/* Un plugin del manifiesto plugins.json. */
struct PluginNova {
	QString id;
	QString nombre;
	QString repo;
	QString categoria;
	QString descripcion;
	QString donde; /* dónde se encuentra en OBS */
	bool pesado = false;
};

/* Funciones sin interfaz, compartidas por el menú y la ventana. */
namespace nova {
QVector<PluginNova> leerManifiesto(const QString &ruta, QString *error = nullptr);
/* id -> versión instalada, desde %ProgramData%\NovaFX\instalado.json */
QMap<QString, QString> leerRegistro(const QString &ruta);
/* id -> última versión, desde la salida JSON de estado.ps1 */
QMap<QString, QString> parsearEstado(const QByteArray &salida, QStringList *errores = nullptr);
/* true si la versión publicada es mayor que la instalada */
bool esMasNueva(const QString &publicada, const QString &instalada);
/* ids instalados con una versión publicada más nueva */
QStringList conActualizacion(const QMap<QString, QString> &instalados, const QMap<QString, QString> &ultimas);
/* Lanza estado.ps1 (busca las últimas versiones en GitHub). nullptr si no se puede en este sistema. */
QProcess *iniciarRevision(const QString &carpetaScripts, QObject *padre);
QString rutaRegistro();
} // namespace nova

class CentroNovaFX : public QDialog {
	Q_OBJECT

public:
	struct Config {
		QString manifiesto;     /* plugins.json */
		QString registro;       /* instalado.json */
		QString carpetaScripts; /* carpeta con estado.ps1 */
		QString version;        /* versión de NovaFX */
		QString urlProyecto;
		QString urlDescarga;     /* página de la última versión del pack */
		bool puedeBuscar = true; /* false fuera de Windows */
	};

	explicit CentroNovaFX(const Config &config, QWidget *parent = nullptr);

	void buscarActualizaciones();
	/* Carga un resultado de estado.ps1 sin lanzar el proceso (también lo usan las pruebas). */
	void aplicarEstado(const QByteArray &salida);
	/* Recalcula las tarjetas (filtro, versiones instaladas). */
	void recargar();

signals:
	void actualizacionesEncontradas(int cantidad);

protected:
	void changeEvent(QEvent *e) override;

private:
	QWidget *crearTarjeta(const PluginNova &p);
	void aplicarTema();
	bool aplicandoTema = false;

	Config cfg;
	QVector<PluginNova> plugins;
	QMap<QString, QString> instalados;
	QMap<QString, QString> ultimas;

	QLineEdit *buscador = nullptr;
	QCheckBox *verTodos = nullptr;
	QLabel *resumen = nullptr;
	QFrame *aviso = nullptr;
	QLabel *textoAviso = nullptr;
	QPushButton *btnBuscar = nullptr;
	QWidget *contenedor = nullptr;
	QGridLayout *grilla = nullptr;
	QProcess *proceso = nullptr;
};
