/*
 * Abre el Centro NovaFX fuera de OBS con datos de ejemplo y guarda capturas de cada pestaña.
 * Sirve para revisar la ventana sin compilar OBS. Ver tests/README.md.
 */
#include <QApplication>
#include <QCheckBox>
#include <QLineEdit>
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
	/* Igual que OBS 33 en Windows: AlternateBase casi blanco aunque el tema sea oscuro. */
	pal.setColor(QPalette::AlternateBase, QColor(0xf2, 0xf2, 0xf2));
	const bool claro = argc > 3 && QString(argv[3]) == "claro";
	if (claro) {
		pal.setColor(QPalette::Window, QColor(0xf3, 0xf4, 0xf6));
		pal.setColor(QPalette::WindowText, QColor(0x1f, 0x23, 0x2b));
		pal.setColor(QPalette::Base, Qt::white);
		pal.setColor(QPalette::Text, QColor(0x1f, 0x23, 0x2b));
		pal.setColor(QPalette::Button, QColor(0xe4, 0xe6, 0xea));
		pal.setColor(QPalette::ButtonText, QColor(0x1f, 0x23, 0x2b));
	}
	app.setPalette(pal);
	app.setStyleSheet("QCheckBox::indicator { width: 14px; height: 14px; border: 1px solid #6a7080; "
			  "border-radius: 3px; background: #16181d; } "
			  "QCheckBox::indicator:checked { background: #3a6cf0; border-color: #6e93f5; }");

	QTemporaryDir tmp;
	const QString registro = QDir(tmp.path()).filePath("instalado.json");
	QFile r(registro);
	r.open(QIODevice::WriteOnly);
	r.write("\xEF\xBB\xBF{\"move\":{\"version\":\"3.2.2\"},\"composite-blur\":{\"version\":\"v1.6.1\"},"
		"\"advanced-masks\":{\"version\":\"v1.6.1\"},\"stroke-glow-shadow\":{\"version\":\"v1.6.1\"},"
		"\"shaderfilter\":{\"version\":\"2.6.1\"},\"waveform\":{\"version\":\"v1.9.0\"},"
		"\"source-clone\":{\"version\":\"0.2.3\"},\"transition-table\":{\"version\":\"0.3.1\"}}");
	r.close();

	CentroNovaFX::Config c;
	c.manifiesto = QString::fromLocal8Bit(argv[1]);
	c.registro = registro;
	c.carpetaScripts = tmp.path();
	c.version = "1.2.0";
	c.urlProyecto = "https://github.com/gonzv10/novafx";
	c.urlDescarga = "https://github.com/gonzv10/NovaFX-Pack/releases/latest";
	c.puedeBuscar = true;

	CentroNovaFX centro(c);
	centro.aplicarEstado(
		"[{\"id\":\"novafx\",\"version\":\"1.0.0\"},{\"id\":\"move\",\"version\":\"3.2.2\"},"
		"{\"id\":\"composite-blur\",\"version\":\"v1.6.1\"},{\"id\":\"waveform\",\"version\":\"v1.9.1\"},"
		"{\"id\":\"source-clone\",\"version\":\"0.2.3\"},{\"id\":\"advanced-masks\",\"version\":\"v1.6.1\"},"
		"{\"id\":\"stroke-glow-shadow\",\"version\":\"v1.6.1\"},{\"id\":\"shaderfilter\",\"version\":\"v1.22\"}]");
	centro.resize(1060, 720);
	centro.show();
	app.processEvents();

	const QString salida = QString::fromLocal8Bit(argv[2]);
	auto foto = [&](const char *nombre) {
		app.processEvents();
		app.processEvents();
		centro.grab().save(
			QDir(salida).filePath(QString("centro-%1%2.png").arg(nombre, claro ? "-claro" : "")));
	};
	foto("tarjetas");
	centro.findChild<QCheckBox *>()->setChecked(true);
	foto("todos");
	centro.findChild<QCheckBox *>()->setChecked(false);
	centro.findChild<QLineEdit *>()->setText("blur");
	foto("buscar");
	printf("capturas guardadas en %s\n", argv[2]);
	return 0;
}
