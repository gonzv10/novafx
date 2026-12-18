/*
NovaFX
Copyright (C) 2026 NovaFX Pack contributors
SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "centro-novafx.hpp"

#include <QCheckBox>
#include <QDesktopServices>
#include <QDir>
#include <QEvent>
#include <QFile>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QProcess>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QStandardPaths>
#include <QUrl>
#include <QVBoxLayout>

/* ------------------------------------------------------------------------------------------ */
/* Funciones sin interfaz                                                                     */
/* ------------------------------------------------------------------------------------------ */

static QByteArray sinBom(QByteArray datos)
{
	if (datos.startsWith("\xEF\xBB\xBF"))
		datos.remove(0, 3);
	return datos.trimmed();
}

QVector<PluginNova> nova::leerManifiesto(const QString &ruta, QString *error)
{
	QVector<PluginNova> lista;
	QFile f(ruta);
	if (!f.open(QIODevice::ReadOnly)) {
		if (error)
			*error = QStringLiteral("No encontré %1").arg(ruta);
		return lista;
	}
	QJsonParseError pe;
	QJsonDocument doc = QJsonDocument::fromJson(sinBom(f.readAll()), &pe);
	if (pe.error != QJsonParseError::NoError) {
		if (error)
			*error = pe.errorString();
		return lista;
	}
	for (const QJsonValue v : doc.object().value("plugins").toArray()) {
		QJsonObject o = v.toObject();
		PluginNova p;
		p.id = o.value("id").toString();
		p.nombre = o.value("nombre").toString();
		p.repo = o.value("repo").toString();
		p.categoria = o.value("categoria").toString();
		p.descripcion = o.value("descripcion").toString();
		p.pesado = o.value("pesado").toBool(false);
		p.donde = o.value("donde").toString();
		if (!p.id.isEmpty())
			lista.append(p);
	}
	return lista;
}

QMap<QString, QString> nova::leerRegistro(const QString &ruta)
{
	QMap<QString, QString> res;
	QFile f(ruta);
	if (!f.open(QIODevice::ReadOnly))
		return res;
	QJsonObject o = QJsonDocument::fromJson(sinBom(f.readAll())).object();
	for (auto it = o.begin(); it != o.end(); ++it)
		res.insert(it.key(), it.value().toObject().value("version").toString());
	return res;
}

QMap<QString, QString> nova::parsearEstado(const QByteArray &salida, QStringList *errores)
{
	QMap<QString, QString> res;
	QByteArray datos = sinBom(salida);
	/* PowerShell a veces escribe avisos antes del JSON: empezamos en el primer '['. */
	int inicio = datos.indexOf('[');
	if (inicio < 0)
		return res;
	QJsonArray arr = QJsonDocument::fromJson(datos.mid(inicio)).array();
	for (const QJsonValue v : arr) {
		QJsonObject o = v.toObject();
		QString id = o.value("id").toString();
		QString ver = o.value("version").toString();
		QString err = o.value("error").toString();
		if (!err.isEmpty() && errores)
			errores->append(QStringLiteral("%1: %2").arg(id, err));
		if (!id.isEmpty() && !ver.isEmpty())
			res.insert(id, ver);
	}
	return res;
}

bool nova::esMasNueva(const QString &publicada, const QString &instalada)
{
	if (publicada.isEmpty() || instalada.isEmpty())
		return false;
	/* Compara los números de la versión ("v1.6.10" > "1.6.9"); ignora letras y prefijos. */
	static const QRegularExpression numeros(QStringLiteral("\\d+"));
	QList<int> a, b;
	for (auto it = numeros.globalMatch(publicada); it.hasNext();)
		a << it.next().captured().toInt();
	for (auto it = numeros.globalMatch(instalada); it.hasNext();)
		b << it.next().captured().toInt();
	if (a.isEmpty() || b.isEmpty())
		return publicada != instalada;
	for (int i = 0; i < qMax(a.size(), b.size()); i++) {
		const int x = i < a.size() ? a[i] : 0;
		const int y = i < b.size() ? b[i] : 0;
		if (x != y)
			return x > y;
	}
	return false;
}

QStringList nova::conActualizacion(const QMap<QString, QString> &instalados, const QMap<QString, QString> &ultimas)
{
	QStringList ids;
	for (auto it = instalados.begin(); it != instalados.end(); ++it) {
		if (esMasNueva(ultimas.value(it.key()), it.value()))
			ids.append(it.key());
	}
	return ids;
}

QString nova::rutaRegistro()
{
	QString pd = qEnvironmentVariable("ProgramData");
	if (pd.isEmpty())
		pd = QDir::tempPath();
	return QDir(pd).filePath(QStringLiteral("NovaFX/instalado.json"));
}

QProcess *nova::iniciarRevision(const QString &carpetaScripts, QObject *padre)
{
#ifdef _WIN32
	QString script = QDir(carpetaScripts).filePath(QStringLiteral("estado.ps1"));
	if (!QFileInfo::exists(script))
		return nullptr;
	auto *p = new QProcess(padre);
	p->setProgram(QStringLiteral("powershell.exe"));
	p->setArguments({"-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-File", script});
	p->start();
	return p;
#else
	Q_UNUSED(carpetaScripts);
	Q_UNUSED(padre);
	return nullptr;
#endif
}

/* ------------------------------------------------------------------------------------------ */
/* Ventana: galería de tarjetas                                                              */
/* ------------------------------------------------------------------------------------------ */

static const int COLUMNAS = 3;

CentroNovaFX::CentroNovaFX(const Config &config, QWidget *parent) : QDialog(parent), cfg(config)
{
	setWindowTitle(QStringLiteral("Centro NovaFX"));
	setMinimumSize(900, 560);
	resize(1000, 680);
	aplicarTema();

	auto *raiz = new QVBoxLayout(this);
	raiz->setContentsMargins(18, 16, 18, 14);
	raiz->setSpacing(12);

	auto *titulo = new QLabel(QStringLiteral("<span style='font-size:22px; font-weight:600;'>NovaFX</span>"
						 "&nbsp;&nbsp;<span style='opacity:0.6;'>v%1</span><br>"
						 "<span style='opacity:0.75;'>Tus plugins de OBS, qué hacen y dónde "
						 "encontrarlos.</span>")
					  .arg(cfg.version.toHtmlEscaped()),
				  this);
	titulo->setTextFormat(Qt::RichText);
	raiz->addWidget(titulo);

	/* Aviso de versión nueva: no instala nada, solo lleva a la descarga. */
	aviso = new QFrame(this);
	aviso->setObjectName(QStringLiteral("avisoNova"));
	auto *layAviso = new QHBoxLayout(aviso);
	textoAviso = new QLabel(aviso);
	textoAviso->setWordWrap(true);
	auto *btnDescargar = new QPushButton(QStringLiteral("Descargar la versión nueva"), aviso);
	layAviso->addWidget(textoAviso, 1);
	layAviso->addWidget(btnDescargar);
	connect(btnDescargar, &QPushButton::clicked, this,
		[this]() { QDesktopServices::openUrl(QUrl(cfg.urlDescarga)); });
	aviso->hide();
	raiz->addWidget(aviso);

	auto *barra = new QHBoxLayout();
	buscador = new QLineEdit(this);
	buscador->setPlaceholderText(QStringLiteral("Buscar plugin o efecto (ej. blur, sombra, audio)…"));
	buscador->setClearButtonEnabled(true);
	verTodos = new QCheckBox(QStringLiteral("Mostrar también los que no tengo"), this);
	btnBuscar = new QPushButton(QStringLiteral("Buscar actualizaciones"), this);
	barra->addWidget(buscador, 1);
	barra->addWidget(verTodos);
	barra->addWidget(btnBuscar);
	raiz->addLayout(barra);

	auto *scroll = new QScrollArea(this);
	scroll->setWidgetResizable(true);
	scroll->setFrameShape(QFrame::NoFrame);
	contenedor = new QWidget(scroll);
	grilla = new QGridLayout(contenedor);
	grilla->setSpacing(12);
	grilla->setContentsMargins(0, 0, 6, 0);
	for (int c = 0; c < COLUMNAS; c++)
		grilla->setColumnStretch(c, 1);
	scroll->setWidget(contenedor);
	raiz->addWidget(scroll, 1);

	auto *pie = new QHBoxLayout();
	resumen = new QLabel(this);
	auto *enlaces = new QLabel(QStringLiteral("<a href='%1'>Página del proyecto</a> · Los efectos son obra de "
						  "sus autores; NovaFX solo los reúne.")
					   .arg(cfg.urlProyecto.toHtmlEscaped()),
				   this);
	enlaces->setOpenExternalLinks(true);
	enlaces->setObjectName(QStringLiteral("dondeNova"));
	pie->addWidget(resumen, 1);
	pie->addWidget(enlaces);
	raiz->addLayout(pie);

	connect(buscador, &QLineEdit::textChanged, this, &CentroNovaFX::recargar);
	connect(verTodos, &QCheckBox::toggled, this, &CentroNovaFX::recargar);
	connect(btnBuscar, &QPushButton::clicked, this, &CentroNovaFX::buscarActualizaciones);
	if (!cfg.puedeBuscar) {
		btnBuscar->setEnabled(false);
		btnBuscar->setToolTip(QStringLiteral("Disponible en OBS para Windows."));
	}

	QString error;
	plugins = nova::leerManifiesto(cfg.manifiesto, &error);
	instalados = nova::leerRegistro(cfg.registro);
	instalados.insert(QStringLiteral("novafx"), cfg.version);
	recargar();
	if (plugins.isEmpty())
		resumen->setText(QStringLiteral("No pude leer la lista de plugins: %1").arg(error));
}

static QString hex(const QColor &c)
{
	return c.name(QColor::HexArgb);
}

/* Mezcla dos colores: t = 0 devuelve a, t = 1 devuelve b. */
static QColor mezcla(const QColor &a, const QColor &b, double t)
{
	return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t, a.greenF() + (b.greenF() - a.greenF()) * t,
				a.blueF() + (b.blueF() - a.blueF()) * t);
}

void CentroNovaFX::aplicarTema()
{
	/* Los colores salen del tema que tenga OBS en este momento (oscuro, claro o personalizado):
	 * fondo de la ventana y color del texto. Las tarjetas son un poco más claras (tema oscuro)
	 * o más oscuras (tema claro) que el fondo. */
	if (aplicandoTema)
		return;
	aplicandoTema = true;
	const QPalette pal = palette();
	const QColor fondo = pal.color(QPalette::Window);
	const QColor texto = pal.color(QPalette::WindowText);
	const bool oscuro = fondo.lightnessF() < 0.5;
	const QColor tarjeta = oscuro ? mezcla(fondo, Qt::white, 0.06) : mezcla(fondo, Qt::black, 0.04);
	const QColor tarjetaVacia = oscuro ? mezcla(fondo, Qt::white, 0.02) : fondo;
	const QColor borde = oscuro ? mezcla(fondo, Qt::white, 0.16) : mezcla(fondo, Qt::black, 0.15);
	const QColor suave = mezcla(texto, fondo, 0.38);
	const QColor verde = oscuro ? QColor(0x34, 0xC7, 0x59) : QColor(0x1E, 0x8E, 0x3E);
	const QColor ambar = oscuro ? QColor(0xFF, 0xB3, 0x40) : QColor(0xB3, 0x6B, 0x00);

	setStyleSheet(
		QStringLiteral(
			"QFrame#tarjetaNova { border: 1px solid %1; border-radius: 10px; background: %2; }"
			"QFrame#tarjetaNova[instalado=\"false\"] { background: %3; }"
			"QFrame#tarjetaNova QLabel { color: %4; background: transparent; }"
			"QLabel#nombreNova { font-size: 15px; font-weight: 600; }"
			"QFrame#tarjetaNova QLabel#categoriaNova, QFrame#tarjetaNova QLabel#dondeNova,"
			"  QLabel#dondeNova { color: %5; }"
			"QLabel#estadoNova { border-radius: 8px; padding: 2px 8px; font-size: 11px; }"
			"QFrame#tarjetaNova QLabel#estadoNova[estado=\"instalado\"] { background: %6; color: %7; }"
			"QFrame#tarjetaNova QLabel#estadoNova[estado=\"nuevo\"] { background: %8; color: %9; }"
			"QFrame#tarjetaNova QLabel#estadoNova[estado=\"no\"] { background: %10; color: %5; }"
			"QFrame#avisoNova { border: 1px solid %9; border-radius: 8px; background: %8; }")
			.arg(hex(borde), hex(tarjeta), hex(tarjetaVacia), hex(texto), hex(suave),
			     hex(QColor(verde.red(), verde.green(), verde.blue(), 45)), hex(verde),
			     hex(QColor(ambar.red(), ambar.green(), ambar.blue(), 45)), hex(ambar),
			     hex(QColor(suave.red(), suave.green(), suave.blue(), 40))));
	aplicandoTema = false;
}

void CentroNovaFX::changeEvent(QEvent *e)
{
	/* Si cambias el tema de OBS con la ventana abierta, se vuelve a pintar con los colores nuevos. */
	if (e->type() == QEvent::PaletteChange || e->type() == QEvent::ApplicationPaletteChange)
		aplicarTema();
	QDialog::changeEvent(e);
}

QWidget *CentroNovaFX::crearTarjeta(const PluginNova &p)
{
	const QString inst = instalados.value(p.id);
	const QString ult = ultimas.value(p.id);

	auto *t = new QFrame(contenedor);
	t->setObjectName(QStringLiteral("tarjetaNova"));
	t->setProperty("instalado", !inst.isEmpty());
	t->setMinimumHeight(170);
	/* La altura crece con el texto (el tema de OBS usa letra más grande que la del sistema). */
	t->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::MinimumExpanding);
	auto *lay = new QVBoxLayout(t);
	lay->setContentsMargins(14, 12, 14, 12);
	lay->setSpacing(6);

	auto *arriba = new QHBoxLayout();
	auto *nombre = new QLabel(p.nombre, t);
	nombre->setObjectName(QStringLiteral("nombreNova"));
	auto *estado = new QLabel(t);
	estado->setObjectName(QStringLiteral("estadoNova"));
	if (inst.isEmpty()) {
		estado->setText(QStringLiteral("No instalado"));
		estado->setProperty("estado", "no");
	} else if (nova::esMasNueva(ult, inst)) {
		estado->setText(QStringLiteral("Nueva: %1").arg(ult));
		estado->setProperty("estado", "nuevo");
	} else {
		estado->setText(QStringLiteral("✓ %1").arg(inst));
		estado->setProperty("estado", "instalado");
	}
	arriba->addWidget(nombre, 1);
	arriba->addWidget(estado, 0, Qt::AlignTop);
	lay->addLayout(arriba);

	auto *categoria = new QLabel(p.categoria, t);
	categoria->setObjectName(QStringLiteral("categoriaNova"));
	lay->addWidget(categoria);

	auto *desc = new QLabel(p.descripcion, t);
	desc->setWordWrap(true);
	desc->setAlignment(Qt::AlignTop | Qt::AlignLeft);
	lay->addWidget(desc, 1);

	if (!p.donde.isEmpty()) {
		auto *donde = new QLabel(QStringLiteral("<b>Dónde:</b> %1").arg(p.donde.toHtmlEscaped()), t);
		donde->setObjectName(QStringLiteral("dondeNova"));
		donde->setWordWrap(true);
		donde->setTextFormat(Qt::RichText);
		lay->addWidget(donde);
	}

	auto *enlace = new QLabel(
		QStringLiteral("<a href='https://github.com/%1'>Página del plugin</a>").arg(p.repo.toHtmlEscaped()), t);
	enlace->setOpenExternalLinks(true);
	lay->addWidget(enlace);
	return t;
}

void CentroNovaFX::recargar()
{
	/* Vacía la grilla. */
	while (QLayoutItem *it = grilla->takeAt(0)) {
		if (QWidget *w = it->widget()) {
			w->hide();
			w->deleteLater();
		}
		delete it;
	}

	const QString filtro = buscador->text().trimmed();
	int n = 0, nInstalados = 0;
	/* Primero los instalados, después el resto (si se pidió verlos). */
	for (int pasada = 0; pasada < 2; pasada++) {
		for (const PluginNova &p : plugins) {
			const bool inst = instalados.contains(p.id);
			if (pasada == 0)
				nInstalados += inst ? 1 : 0;
			if ((pasada == 0) != inst)
				continue;
			if (!inst && !verTodos->isChecked())
				continue;
			if (!filtro.isEmpty() && !p.nombre.contains(filtro, Qt::CaseInsensitive) &&
			    !p.descripcion.contains(filtro, Qt::CaseInsensitive) &&
			    !p.categoria.contains(filtro, Qt::CaseInsensitive))
				continue;
			grilla->addWidget(crearTarjeta(p), n / COLUMNAS, n % COLUMNAS);
			n++;
		}
	}
	for (int f = 0; f <= n / COLUMNAS + 1; f++)
		grilla->setRowStretch(f, 0);
	grilla->setRowStretch(n / COLUMNAS + 1, 1);
	grilla->setAlignment(Qt::AlignTop);

	resumen->setText(n == 0 ? QStringLiteral("No hay plugins que coincidan con «%1».").arg(filtro)
				: QStringLiteral("%1 de %2 plugins instalados").arg(nInstalados).arg(plugins.size()));
}

void CentroNovaFX::buscarActualizaciones()
{
	if (proceso)
		return;
	proceso = nova::iniciarRevision(cfg.carpetaScripts, this);
	if (!proceso) {
		resumen->setText(QStringLiteral("No pude buscar actualizaciones en este sistema."));
		return;
	}
	btnBuscar->setEnabled(false);
	btnBuscar->setText(QStringLiteral("Buscando…"));

	connect(proceso, &QProcess::finished, this, [this](int, QProcess::ExitStatus) {
		QByteArray salida = proceso->readAllStandardOutput();
		proceso->deleteLater();
		proceso = nullptr;
		btnBuscar->setEnabled(true);
		btnBuscar->setText(QStringLiteral("Buscar actualizaciones"));
		aplicarEstado(salida);
	});
	connect(proceso, &QProcess::errorOccurred, this, [this](QProcess::ProcessError) {
		if (!proceso)
			return;
		btnBuscar->setEnabled(true);
		btnBuscar->setText(QStringLiteral("Buscar actualizaciones"));
		resumen->setText(QStringLiteral("No se pudo revisar si hay versiones nuevas."));
	});
}

void CentroNovaFX::aplicarEstado(const QByteArray &salida)
{
	ultimas = nova::parsearEstado(salida);
	instalados = nova::leerRegistro(cfg.registro);
	instalados.insert(QStringLiteral("novafx"), cfg.version);

	const QStringList ids = nova::conActualizacion(instalados, ultimas);
	if (ids.isEmpty()) {
		aviso->hide();
		if (!ultimas.isEmpty())
			btnBuscar->setText(QStringLiteral("Todo al día ✓"));
	} else {
		QStringList nombres;
		for (const PluginNova &p : plugins)
			if (ids.contains(p.id))
				nombres << p.nombre;
		textoAviso->setText(QStringLiteral("<b>Hay %1 versión(es) nueva(s):</b> %2.<br>Descarga e instala la "
						   "última versión de NovaFX Pack para actualizarlos.")
					    .arg(ids.size())
					    .arg(nombres.join(QStringLiteral(", ")).toHtmlEscaped()));
		aviso->show();
	}
	recargar();
	emit actualizacionesEncontradas(ids.size());
}
