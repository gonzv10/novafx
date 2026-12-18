/*
NovaFX
Copyright (C) 2026 NovaFX Pack contributors
SPDX-License-Identifier: GPL-2.0-or-later
*/

/* Menú "NovaFX" en la barra de OBS, revisión de actualizaciones al abrir y atajo para agregar
 * las zonas seguras de TikTok a la escena actual. */

#include <obs-module.h>
#include <obs-frontend-api.h>
#include <plugin-support.h>

#include <cstring>

#include <QAction>
#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPointer>
#include <QProcess>
#include <QSettings>
#include <QUrl>

#include "centro-novafx.hpp"

/* Repositorio del proyecto en GitHub. */
#define NOVAFX_URL "https://github.com/gonzv10/novafx"
#define NOVAFX_DESCARGA "https://github.com/gonzv10/NovaFX-Pack/releases/latest"
#define HORAS_ENTRE_REVISIONES 12

static QPointer<QMenu> menu_nova;
static QPointer<QAction> accion_act;
static QPointer<CentroNovaFX> centro;

static QString ruta_datos(const char *archivo)
{
	char *p = obs_module_file(archivo);
	QString s = p ? QString::fromUtf8(p) : QString();
	bfree(p);
	return s;
}

static QMainWindow *ventana_obs()
{
	return static_cast<QMainWindow *>(obs_frontend_get_main_window());
}

static void marcar_actualizaciones(int n)
{
	if (!menu_nova || !accion_act)
		return;
	menu_nova->setTitle(n > 0 ? QStringLiteral("NovaFX (%1)").arg(n) : QStringLiteral("NovaFX"));
	accion_act->setText(n > 0 ? QStringLiteral("Hay %1 versión(es) nueva(s): ver…").arg(n)
				  : QStringLiteral("Buscar actualizaciones…"));
}

static CentroNovaFX *abrir_centro()
{
	if (!centro) {
		CentroNovaFX::Config c;
		c.manifiesto = ruta_datos("plugins.json");
		c.carpetaScripts = ruta_datos("scripts");
		c.registro = nova::rutaRegistro();
		c.version = QString::fromUtf8(PLUGIN_VERSION);
		c.urlProyecto = QStringLiteral(NOVAFX_URL);
		c.urlDescarga = QStringLiteral(NOVAFX_DESCARGA);
#ifdef _WIN32
		c.puedeBuscar = true;
#else
		c.puedeBuscar = false;
#endif
		centro = new CentroNovaFX(c, ventana_obs());
		centro->setAttribute(Qt::WA_DeleteOnClose);
		QObject::connect(centro, &CentroNovaFX::actualizacionesEncontradas, centro, marcar_actualizaciones);
	}
	centro->show();
	centro->raise();
	centro->activateWindow();
	return centro;
}

static bool buscar_zonas(obs_scene_t *, obs_sceneitem_t *item, void *param)
{
	obs_source_t *s = obs_sceneitem_get_source(item);
	if (strcmp(obs_source_get_id(s), "novafx_zonas_tiktok") == 0) {
		*static_cast<obs_sceneitem_t **>(param) = item;
		return false;
	}
	return true;
}

static void agregar_zonas()
{
	obs_source_t *escena_src = obs_frontend_get_current_scene();
	obs_scene_t *escena = obs_scene_from_source(escena_src);
	if (!escena) {
		obs_source_release(escena_src);
		return;
	}

	obs_sceneitem_t *item = nullptr;
	obs_scene_enum_items(escena, buscar_zonas, &item);
	if (!item) {
		/* Nombre único para no chocar con otra fuente que se llame igual. */
		QString base = QString::fromUtf8(obs_module_text("ZonasTikTok"));
		QString nombre = base;
		for (int i = 2;; i++) {
			obs_source_t *existe = obs_get_source_by_name(nombre.toUtf8().constData());
			if (!existe)
				break;
			obs_source_release(existe);
			nombre = QStringLiteral("%1 %2").arg(base).arg(i);
		}
		obs_source_t *zonas =
			obs_source_create("novafx_zonas_tiktok", nombre.toUtf8().constData(), nullptr, nullptr);
		item = obs_scene_add(escena, zonas);
		obs_source_release(zonas);
	}
	if (item) {
		obs_sceneitem_set_visible(item, true);
		obs_sceneitem_set_order(item, OBS_ORDER_MOVE_TOP);
		obs_sceneitem_set_locked(item, true);
	}

	struct obs_video_info ovi;
	if (obs_get_video_info(&ovi) && ovi.base_width > ovi.base_height) {
		QMessageBox::information(ventana_obs(), QStringLiteral("NovaFX"),
					 QStringLiteral("Agregué las zonas, pero tu lienzo es horizontal (%1x%2).\n"
							"Las zonas de TikTok están pensadas para un lienzo vertical, "
							"por ejemplo 1080x1920 (Ajustes → Video).")
						 .arg(ovi.base_width)
						 .arg(ovi.base_height));
	}
	obs_source_release(escena_src);
}

static void revision_silenciosa()
{
	/* Revisa en segundo plano, como mucho cada 12 horas, para no gastar el límite de GitHub. */
	QSettings conf(QStringLiteral("NovaFX"), QStringLiteral("NovaFX"));
	QDateTime ultima = conf.value(QStringLiteral("ultimaRevision")).toDateTime();
	if (ultima.isValid() && ultima.secsTo(QDateTime::currentDateTimeUtc()) < HORAS_ENTRE_REVISIONES * 3600) {
		marcar_actualizaciones(conf.value(QStringLiteral("pendientes"), 0).toInt());
		return;
	}
	QProcess *p = nova::iniciarRevision(ruta_datos("scripts"), menu_nova);
	if (!p)
		return;
	QObject::connect(p, &QProcess::finished, p, [p](int, QProcess::ExitStatus) {
		auto ultimas = nova::parsearEstado(p->readAllStandardOutput());
		auto instalados = nova::leerRegistro(nova::rutaRegistro());
		instalados.insert(QStringLiteral("novafx"), QString::fromUtf8(PLUGIN_VERSION));
		if (!ultimas.isEmpty()) {
			int n = nova::conActualizacion(instalados, ultimas).size();
			QSettings conf(QStringLiteral("NovaFX"), QStringLiteral("NovaFX"));
			conf.setValue(QStringLiteral("ultimaRevision"), QDateTime::currentDateTimeUtc());
			conf.setValue(QStringLiteral("pendientes"), n);
			marcar_actualizaciones(n);
		}
		p->deleteLater();
	});
}

static void crear_menu()
{
	QMainWindow *main = ventana_obs();
	if (!main || menu_nova)
		return;
	QMenuBar *barra = main->menuBar();
	menu_nova = new QMenu(QStringLiteral("NovaFX"), barra);

	QAction *a = menu_nova->addAction(QStringLiteral("Mis plugins (Centro NovaFX)…"));
	QObject::connect(a, &QAction::triggered, []() { abrir_centro(); });

	accion_act = menu_nova->addAction(QStringLiteral("Buscar actualizaciones…"));
	QObject::connect(accion_act, &QAction::triggered, []() {
		CentroNovaFX *c = abrir_centro();
		c->buscarActualizaciones();
	});

	menu_nova->addSeparator();
	a = menu_nova->addAction(QStringLiteral("Agregar zonas seguras de TikTok"));
	QObject::connect(a, &QAction::triggered, agregar_zonas);

	menu_nova->addSeparator();
	a = menu_nova->addAction(QStringLiteral("Página del proyecto"));
	QObject::connect(a, &QAction::triggered, []() { QDesktopServices::openUrl(QUrl(QStringLiteral(NOVAFX_URL))); });
	a = menu_nova->addAction(QStringLiteral("Acerca de NovaFX"));
	QObject::connect(a, &QAction::triggered, []() {
		QMessageBox::about(ventana_obs(), QStringLiteral("Acerca de NovaFX"),
				   QStringLiteral(
					   "<b>NovaFX %1</b><br>Los mejores plugins gratis de OBS en un solo lugar."
					   "<br><br>Cada plugin se descarga desde la página oficial de su autor; "
					   "todo el mérito de esos efectos es de ellos.<br><br>"
					   "<a href='%2'>Página del proyecto</a> · Licencia GPL-2.0<br>"
					   "Proyecto independiente, sin relación con OBS Project.")
					   .arg(QString::fromUtf8(PLUGIN_VERSION), QStringLiteral(NOVAFX_URL)));
	});

	/* Va justo antes del menú Ayuda, que es el último de la barra. */
	QList<QAction *> acciones = barra->actions();
	barra->insertMenu(acciones.isEmpty() ? nullptr : acciones.last(), menu_nova);

	revision_silenciosa();
}

static void al_evento(enum obs_frontend_event evento, void *)
{
	if (evento == OBS_FRONTEND_EVENT_FINISHED_LOADING)
		crear_menu();
}

extern "C" void novafx_menu_iniciar(void)
{
	obs_frontend_add_event_callback(al_evento, nullptr);
}

extern "C" void novafx_menu_terminar(void)
{
	obs_frontend_remove_event_callback(al_evento, nullptr);
	if (centro)
		centro->close();
	if (menu_nova)
		delete menu_nova;
}
