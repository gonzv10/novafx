/*
 * Abre el Centro NovaFX fuera de OBS con datos de ejemplo y guarda capturas de cada pestaña.
 * Sirve para revisar la ventana sin compilar OBS. Ver tests/README.md.
 */
#include <QApplication>
#include <QCheckBox>
#include <QDir>
#include <QFile>
#include <QPalette>
#include <QStyleFactory>
#include <QTabWidget>
#include <QTemporaryDir>

#include "centro-novafx.hpp"

int main(int argc, char **argv)
{
	if (argc < 3) {
		fprintf(stderr, "uso: %s plugins.json carpeta_salida\n", argv[0]);
		return 2;
	}
	QApplication app(argc, argv);

	/* Colores parecidos al tema oscuro de OBS (Yami). */
	app.setStyle(QStyleFactory::create("Fusion"));
	QPalette pal;
	pal.setColor(QPalette::Window, QColor(0x1d, 0x1f, 0x26));
	pal.setColor(QPalette::WindowText, QColor(0xe8, 0xea, 0xf0));
	pal.setColor(QPalette::Base, QColor(0x16, 0x18, 0x1d));
	pal.setColor(QPalette::AlternateBase, QColor(0x22, 0x25, 0x2d));
	pal.setColor(QPalette::Text, QColor(0xe8, 0xea, 0xf0));
	pal.setColor(QPalette::Button, QColor(0x2f, 0x33, 0x3d));
	pal.setColor(QPalette::ButtonText, QColor(0xe8, 0xea, 0xf0));
	pal.setColor(QPalette::Highlight, QColor(0x28, 0x4c, 0xb8));
	pal.setColor(QPalette::HighlightedText, Qt::white);
	pal.setColor(QPalette::Light, QColor(0x6a, 0x70, 0x80));
	pal.setColor(QPalette::Midlight, QColor(0x4a, 0x4f, 0x5c));
	pal.setColor(QPalette::Mid, QColor(0x3a, 0x3e, 0x48));
	pal.setColor(QPalette::Dark, QColor(0x10, 0x11, 0x14));
	app.setPalette(pal);
	app.setStyleSheet("QCheckBox::indicator { width: 14px; height: 14px; border: 1px solid #6a7080; "
			  "border-radius: 3px; background: #16181d; } "
			  "QCheckBox::indicator:checked { background: #3a6cf0; border-color: #6e93f5; }");

	QTemporaryDir tmp;
	const QString registro = QDir(tmp.path()).filePath("instalado.json");
	QFile r(registro);
	r.open(QIODevice::WriteOnly);
	r.write("\xEF\xBB\xBF{\"move\":{\"version\":\"3.2.1\"},\"composite-blur\":{\"version\":\"v1.6.1\"},"
		"\"waveform\":{\"version\":\"v1.9.0\"},\"source-clone\":{\"version\":\"0.2.3\"}}");
	r.close();

	CentroNovaFX::Config c;
	c.manifiesto = QString::fromLocal8Bit(argv[1]);
	c.registro = registro;
	c.carpetaScripts = tmp.path();
	c.obsExe = "obs64.exe";
	c.version = "1.0.0";
	c.urlProyecto = "https://github.com/TU-USUARIO/novafx";
	c.puedeInstalar = true;

	CentroNovaFX centro(c);
	centro.aplicarEstado(
		"[{\"id\":\"novafx\",\"version\":\"1.0.0\"},{\"id\":\"move\",\"version\":\"3.2.2\"},"
		"{\"id\":\"composite-blur\",\"version\":\"v1.6.1\"},{\"id\":\"waveform\",\"version\":\"v1.9.1\"},"
		"{\"id\":\"source-clone\",\"version\":\"0.2.3\"},{\"id\":\"advanced-masks\",\"version\":\"v1.6.1\"},"
		"{\"id\":\"stroke-glow-shadow\",\"version\":\"v1.6.1\"},{\"id\":\"shaderfilter\",\"version\":\"v1.22\"}]");
	for (QCheckBox *cb : centro.findChildren<QCheckBox *>()) {
		const QString id = cb->property("pluginId").toString();
		if (id == "advanced-masks" || id == "shaderfilter" || id == "waveform")
			cb->setChecked(true);
	}
	centro.resize(980, 640);
	centro.show();
	app.processEvents();

	const QString salida = QString::fromLocal8Bit(argv[2]);
	const char *nombres[] = {"plugins", "actualizaciones", "acerca"};
	for (int i = 0; i < 3; i++) {
		centro.mostrarPestana(static_cast<CentroNovaFX::Pestana>(i));
		app.processEvents();
		centro.grab().save(QDir(salida).filePath(QString("centro-%1.png").arg(nombres[i])));
	}
	printf("capturas guardadas en %s\n", argv[2]);
	return 0;
}
