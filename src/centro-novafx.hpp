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

class QLabel;
class QListWidget;
class QProcess;
class QPushButton;
class QTabWidget;
class QTreeWidget;

/* Un plugin del manifiesto plugins.json. */
struct PluginNova {
	QString id;
	QString nombre;
	QString repo;
	QString categoria;
	QString descripcion;
	bool pesado = false;
};

/* Funciones sin interfaz, compartidas por el menú y la ventana. */
namespace nova {
QVector<PluginNova> leerManifiesto(const QString &ruta, QString *error = nullptr);
/* id -> versión instalada, desde %ProgramData%\NovaFX\instalado.json */
QMap<QString, QString> leerRegistro(const QString &ruta);
/* id -> última versión, desde la salida JSON de estado.ps1 */
QMap<QString, QString> parsearEstado(const QByteArray &salida, QStringList *errores = nullptr);
/* ids instalados cuya versión es distinta de la última publicada */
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
		QString carpetaScripts; /* carpeta con install.ps1, estado.ps1, actualizar.ps1 */
		QString obsExe;         /* ruta de obs64.exe para reabrir OBS */
		QString version;        /* versión de NovaFX */
		QString urlProyecto;
		bool puedeInstalar = true; /* false fuera de Windows */
	};

	enum Pestana { Plugins = 0, Actualizaciones = 1, AcercaDe = 2 };

	explicit CentroNovaFX(const Config &config, QWidget *parent = nullptr);

	void mostrarPestana(Pestana p);
	void buscarActualizaciones();
	/* Carga un resultado de estado.ps1 sin lanzar el proceso (también lo usan las pruebas). */
	void aplicarEstado(const QByteArray &salida);

signals:
	/* Pide al menú que cierre OBS para que el instalador pueda reemplazar los plugins. */
	void cerrarObsSolicitado();
	void actualizacionesEncontradas(int cantidad);

private:
	void construirPestanaPlugins();
	void construirPestanaActualizaciones();
	void construirPestanaAcercaDe();
	void recargarLista();
	void instalar(const QStringList &ids, bool actualizarTodo);
	QStringList seleccionados() const;

	Config cfg;
	QVector<PluginNova> plugins;
	QMap<QString, QString> instalados;
	QMap<QString, QString> ultimas;

	QTabWidget *tabs = nullptr;
	QTreeWidget *arbol = nullptr;
	QLabel *resumen = nullptr;
	QPushButton *btnBuscar = nullptr;
	QPushButton *btnInstalar = nullptr;
	QLabel *estadoAct = nullptr;
	QListWidget *listaAct = nullptr;
	QPushButton *btnBuscar2 = nullptr;
	QPushButton *btnActualizarTodo = nullptr;
	QProcess *proceso = nullptr;
};
