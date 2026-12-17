/*
NovaFX
Copyright (C) 2026 NovaFX Pack contributors
SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "centro-novafx.hpp"

#include <QCheckBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTreeWidget>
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
	for (const QJsonValue &v : doc.object().value("plugins").toArray()) {
		QJsonObject o = v.toObject();
		PluginNova p;
		p.id = o.value("id").toString();
		p.nombre = o.value("nombre").toString();
		p.repo = o.value("repo").toString();
		p.categoria = o.value("categoria").toString();
		p.descripcion = o.value("descripcion").toString();
		p.pesado = o.value("pesado").toBool(false);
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
	for (const QJsonValue &v : arr) {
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

QStringList nova::conActualizacion(const QMap<QString, QString> &instalados, const QMap<QString, QString> &ultimas)
{
	QStringList ids;
	for (auto it = instalados.begin(); it != instalados.end(); ++it) {
		QString ultima = ultimas.value(it.key());
		if (!ultima.isEmpty() && ultima != it.value())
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
/* Ventana                                                                                    */
/* ------------------------------------------------------------------------------------------ */

enum Columna { ColPlugin = 0, ColDescripcion, ColInstalado, ColDisponible };

CentroNovaFX::CentroNovaFX(const Config &config, QWidget *parent) : QDialog(parent), cfg(config)
{
	setWindowTitle(QStringLiteral("Centro NovaFX"));
	setMinimumSize(820, 520);
	resize(900, 600);

	auto *raiz = new QVBoxLayout(this);
	raiz->setContentsMargins(18, 16, 18, 16);
	raiz->setSpacing(12);

	auto *titulo =
		new QLabel(QStringLiteral("<span style='font-size:22px; font-weight:600;'>NovaFX</span>"
					  "&nbsp;&nbsp;<span style='opacity:0.6;'>v%1</span><br>"
					  "<span style='opacity:0.75;'>Tus plugins de OBS en un solo lugar.</span>")
				   .arg(cfg.version.toHtmlEscaped()),
			   this);
	titulo->setTextFormat(Qt::RichText);
	raiz->addWidget(titulo);

	tabs = new QTabWidget(this);
	raiz->addWidget(tabs, 1);

	construirPestanaPlugins();
	construirPestanaActualizaciones();
	construirPestanaAcercaDe();

	QString error;
	plugins = nova::leerManifiesto(cfg.manifiesto, &error);
	instalados = nova::leerRegistro(cfg.registro);
	instalados.insert(QStringLiteral("novafx"), cfg.version);
	recargarLista();
	if (plugins.isEmpty())
		resumen->setText(QStringLiteral("No pude leer la lista de plugins: %1").arg(error));
}

void CentroNovaFX::construirPestanaPlugins()
{
	auto *pagina = new QWidget(this);
	auto *lay = new QVBoxLayout(pagina);

	arbol = new QTreeWidget(pagina);
	arbol->setColumnCount(4);
	arbol->setHeaderLabels({QStringLiteral("Plugin"), QStringLiteral("Qué hace"), QStringLiteral("Instalado"),
				QStringLiteral("Disponible")});
	arbol->setRootIsDecorated(false);
	arbol->setAlternatingRowColors(true);
	arbol->setUniformRowHeights(true);
	arbol->header()->setStretchLastSection(false);
	arbol->header()->setSectionResizeMode(ColPlugin, QHeaderView::Fixed);
	arbol->header()->resizeSection(ColPlugin, 230);
	arbol->header()->setSectionResizeMode(ColDescripcion, QHeaderView::Stretch);
	arbol->header()->setSectionResizeMode(ColInstalado, QHeaderView::ResizeToContents);
	arbol->header()->setSectionResizeMode(ColDisponible, QHeaderView::ResizeToContents);
	lay->addWidget(arbol, 1);

	auto *fila = new QHBoxLayout();
	resumen = new QLabel(pagina);
	fila->addWidget(resumen, 1);
	btnBuscar = new QPushButton(QStringLiteral("Buscar actualizaciones"), pagina);
	btnInstalar = new QPushButton(QStringLiteral("Instalar o actualizar marcados"), pagina);
	btnInstalar->setDefault(true);
	fila->addWidget(btnBuscar);
	fila->addWidget(btnInstalar);
	lay->addLayout(fila);

	connect(btnBuscar, &QPushButton::clicked, this, &CentroNovaFX::buscarActualizaciones);
	connect(btnInstalar, &QPushButton::clicked, this, [this]() {
		QStringList ids = seleccionados();
		if (ids.isEmpty()) {
			QMessageBox::information(this, QStringLiteral("NovaFX"),
						 QStringLiteral("Marca al menos un plugin en la lista."));
			return;
		}
		instalar(ids, false);
	});

	tabs->addTab(pagina, QStringLiteral("Plugins"));
}

void CentroNovaFX::construirPestanaActualizaciones()
{
	auto *pagina = new QWidget(this);
	auto *lay = new QVBoxLayout(pagina);
	estadoAct = new QLabel(QStringLiteral("Toca «Buscar actualizaciones» para revisar si hay versiones nuevas."),
			       pagina);
	estadoAct->setWordWrap(true);
	lay->addWidget(estadoAct);
	listaAct = new QListWidget(pagina);
	lay->addWidget(listaAct, 1);
	auto *fila = new QHBoxLayout();
	fila->addStretch(1);
	btnBuscar2 = new QPushButton(QStringLiteral("Buscar actualizaciones"), pagina);
	btnActualizarTodo = new QPushButton(QStringLiteral("Actualizar todo"), pagina);
	btnActualizarTodo->setEnabled(false);
	fila->addWidget(btnBuscar2);
	fila->addWidget(btnActualizarTodo);
	lay->addLayout(fila);

	connect(btnBuscar2, &QPushButton::clicked, this, &CentroNovaFX::buscarActualizaciones);
	connect(btnActualizarTodo, &QPushButton::clicked, this, [this]() { instalar({}, true); });

	tabs->addTab(pagina, QStringLiteral("Actualizaciones"));
}

void CentroNovaFX::construirPestanaAcercaDe()
{
	auto *pagina = new QWidget(this);
	auto *lay = new QVBoxLayout(pagina);
	auto *texto = new QLabel(pagina);
	texto->setTextFormat(Qt::RichText);
	texto->setOpenExternalLinks(true);
	texto->setWordWrap(true);
	texto->setAlignment(Qt::AlignTop | Qt::AlignLeft);
	texto->setText(
		QStringLiteral("<p><b>NovaFX %1</b>: los mejores plugins gratis de OBS, en un solo lugar.</p>"
			       "<p>NovaFX no copia los plugins de otros: cada uno se descarga desde la página "
			       "oficial de su autor. Todo el mérito de esos efectos es de ellos.</p>"
			       "<p><b>Incluye:</b> la fuente <i>Zonas seguras de TikTok</i>, que marca lo que tapa "
			       "la interfaz de TikTok LIVE. Agrégala desde <i>NovaFX → Agregar zonas seguras de "
			       "TikTok</i>.</p>"
			       "<p><a href='%2'>Página del proyecto</a> · Licencia GPL-2.0</p>"
			       "<p style='opacity:0.6;'>Proyecto independiente, sin relación con OBS Project ni con "
			       "los autores de los plugins.</p>")
			.arg(cfg.version.toHtmlEscaped(), cfg.urlProyecto.toHtmlEscaped()));
	lay->addWidget(texto, 1);
	tabs->addTab(pagina, QStringLiteral("Acerca de"));
}

void CentroNovaFX::recargarLista()
{
	QStringList marcados = seleccionados();
	arbol->clear();
	QMap<QString, QTreeWidgetItem *> categorias;
	int nInstalados = 0, nActualizables = 0;
	QFont negrita = arbol->font();
	negrita.setBold(true);

	for (const PluginNova &p : plugins) {
		QTreeWidgetItem *cat = categorias.value(p.categoria);
		if (!cat) {
			cat = new QTreeWidgetItem(arbol);
			cat->setText(ColPlugin, p.categoria);
			cat->setFont(ColPlugin, negrita);
			cat->setFlags(Qt::ItemIsEnabled);
			cat->setFirstColumnSpanned(true);
			categorias.insert(p.categoria, cat);
		}
		auto *it = new QTreeWidgetItem(cat);
		it->setData(ColPlugin, Qt::UserRole, p.id);
		it->setText(ColDescripcion, p.descripcion);
		it->setToolTip(ColDescripcion, p.descripcion);
		it->setToolTip(ColPlugin, QStringLiteral("https://github.com/%1").arg(p.repo));

		const QString inst = instalados.value(p.id);
		const QString ult = ultimas.value(p.id);
		it->setText(ColInstalado, inst.isEmpty() ? QStringLiteral("—") : inst);
		if (!inst.isEmpty())
			nInstalados++;

		if (ult.isEmpty()) {
			it->setText(ColDisponible, QStringLiteral("—"));
		} else if (inst.isEmpty()) {
			it->setText(ColDisponible, ult);
		} else if (ult != inst) {
			it->setText(ColDisponible, QStringLiteral("%1  · nueva").arg(ult));
			it->setForeground(ColDisponible, QColor(0x34, 0xC7, 0x59));
			nActualizables++;
		} else {
			it->setText(ColDisponible, QStringLiteral("al día"));
		}

		/* Casilla real (QCheckBox) para que el tema de OBS la dibuje bien. */
		auto *casilla = new QCheckBox(p.nombre);
		casilla->setChecked(marcados.contains(p.id));
		casilla->setProperty("pluginId", p.id);
		connect(casilla, &QCheckBox::toggled, this, [this]() {
			const int n = seleccionados().size();
			btnInstalar->setText(n == 0 ? QStringLiteral("Instalar o actualizar marcados")
						    : QStringLiteral("Instalar o actualizar (%1)").arg(n));
		});
		arbol->setItemWidget(it, ColPlugin, casilla);
		it->setFlags(Qt::ItemIsEnabled);
		if (p.pesado)
			it->setText(ColDescripcion, p.descripcion + QStringLiteral("  (pesado)"));
	}
	arbol->expandAll();

	QString txt = QStringLiteral("%1 plugins · %2 instalados").arg(plugins.size()).arg(nInstalados);
	if (!ultimas.isEmpty())
		txt += nActualizables ? QStringLiteral(" · %1 con actualización").arg(nActualizables)
				      : QStringLiteral(" · todo al día");
	resumen->setText(txt);

	if (!cfg.puedeInstalar) {
		const QString motivo = QStringLiteral("Disponible solo en OBS para Windows.");
		for (QPushButton *b : {btnBuscar, btnInstalar, btnBuscar2, btnActualizarTodo}) {
			b->setEnabled(false);
			b->setToolTip(motivo);
		}
	}
}

QStringList CentroNovaFX::seleccionados() const
{
	QStringList ids;
	if (!arbol)
		return ids;
	for (int c = 0; c < arbol->topLevelItemCount(); c++) {
		QTreeWidgetItem *cat = arbol->topLevelItem(c);
		for (int i = 0; i < cat->childCount(); i++) {
			QTreeWidgetItem *it = cat->child(i);
			auto *casilla = qobject_cast<QCheckBox *>(arbol->itemWidget(it, ColPlugin));
			if (casilla && casilla->isChecked())
				ids.append(it->data(ColPlugin, Qt::UserRole).toString());
		}
	}
	return ids;
}

void CentroNovaFX::mostrarPestana(Pestana p)
{
	tabs->setCurrentIndex(static_cast<int>(p));
}

void CentroNovaFX::buscarActualizaciones()
{
	if (proceso)
		return;
	proceso = nova::iniciarRevision(cfg.carpetaScripts, this);
	if (!proceso) {
		estadoAct->setText(QStringLiteral("No pude buscar actualizaciones en este sistema."));
		return;
	}
	for (QPushButton *b : {btnBuscar, btnBuscar2})
		b->setEnabled(false);
	estadoAct->setText(QStringLiteral("Buscando versiones nuevas en GitHub…"));
	resumen->setText(QStringLiteral("Buscando versiones nuevas en GitHub…"));

	connect(proceso, &QProcess::finished, this, [this](int codigo, QProcess::ExitStatus) {
		QByteArray salida = proceso->readAllStandardOutput();
		QByteArray errores = proceso->readAllStandardError();
		proceso->deleteLater();
		proceso = nullptr;
		for (QPushButton *b : {btnBuscar, btnBuscar2})
			b->setEnabled(true);
		if (codigo != 0 && salida.indexOf('[') < 0) {
			estadoAct->setText(QStringLiteral("No se pudo revisar: %1")
						   .arg(QString::fromLocal8Bit(errores).trimmed().left(300)));
			recargarLista();
			return;
		}
		aplicarEstado(salida);
	});
	connect(proceso, &QProcess::errorOccurred, this, [this](QProcess::ProcessError) {
		if (!proceso)
			return;
		estadoAct->setText(QStringLiteral("No se pudo abrir PowerShell para revisar."));
		for (QPushButton *b : {btnBuscar, btnBuscar2})
			b->setEnabled(true);
	});
}

void CentroNovaFX::aplicarEstado(const QByteArray &salida)
{
	QStringList errores;
	ultimas = nova::parsearEstado(salida, &errores);
	instalados = nova::leerRegistro(cfg.registro);
	instalados.insert(QStringLiteral("novafx"), cfg.version);

	QStringList ids = nova::conActualizacion(instalados, ultimas);
	listaAct->clear();
	for (const QString &id : ids) {
		QString nombre = id;
		for (const PluginNova &p : plugins)
			if (p.id == id)
				nombre = p.nombre;
		listaAct->addItem(
			QStringLiteral("%1:  %2  →  %3").arg(nombre, instalados.value(id), ultimas.value(id)));
	}
	if (ids.isEmpty())
		estadoAct->setText(ultimas.isEmpty() ? QStringLiteral("No se pudo leer ninguna versión desde GitHub.")
						     : QStringLiteral("Todo está al día."));
	else
		estadoAct->setText(QStringLiteral("Hay %1 actualización(es) disponible(s).").arg(ids.size()));
	if (!errores.isEmpty())
		estadoAct->setText(estadoAct->text() + QStringLiteral("\nAvisos: ") +
				   errores.join(QStringLiteral("; ")));
	btnActualizarTodo->setEnabled(cfg.puedeInstalar && !ids.isEmpty());
	recargarLista();
	emit actualizacionesEncontradas(ids.size());
}

static bool copiarCarpeta(const QString &origen, const QString &destino)
{
	QDir().mkpath(destino);
	for (const QFileInfo &fi : QDir(origen).entryInfoList(QDir::Files)) {
		QString final = QDir(destino).filePath(fi.fileName());
		QFile::remove(final);
		if (!QFile::copy(fi.absoluteFilePath(), final))
			return false;
	}
	return true;
}

void CentroNovaFX::instalar(const QStringList &ids, bool actualizarTodo)
{
	if (!cfg.puedeInstalar)
		return;
	QString detalle = actualizarTodo ? QStringLiteral("todos los plugins con versión nueva")
					 : QStringLiteral("%1 plugin(s)").arg(ids.size());
	auto r = QMessageBox::question(
		this, QStringLiteral("Instalar con NovaFX"),
		QStringLiteral("Para instalar %1, OBS tiene que cerrarse un momento.\n\n"
			       "NovaFX va a cerrar OBS, pedir permiso de administrador, instalar y volver a "
			       "abrir OBS. Tus escenas no se pierden.\n\n¿Continuar?")
			.arg(detalle));
	if (r != QMessageBox::Yes)
		return;

	/* Copia los scripts a una carpeta temporal: así se pueden actualizar los archivos de NovaFX
	 * mientras el instalador corre. */
	QString temp = QDir(QDir::tempPath()).filePath(QStringLiteral("NovaFX-instalador"));
	QDir(temp).removeRecursively();
	bool ok = copiarCarpeta(cfg.carpetaScripts, QDir(temp).filePath(QStringLiteral("scripts"))) &&
		  QFile::copy(cfg.manifiesto, QDir(temp).filePath(QStringLiteral("plugins.json")));
	if (!ok) {
		QMessageBox::warning(this, QStringLiteral("NovaFX"),
				     QStringLiteral("No pude preparar el instalador en %1.").arg(temp));
		return;
	}

	QStringList args = {"-NoProfile",
			    "-ExecutionPolicy",
			    "Bypass",
			    "-File",
			    QDir(temp).filePath(QStringLiteral("scripts/actualizar.ps1")),
			    "-ObsExe",
			    cfg.obsExe};
	if (actualizarTodo)
		args << "-Actualizar";
	else
		args << "-Plugins" << ids.join(',');

	if (!QProcess::startDetached(QStringLiteral("powershell.exe"), args)) {
		QMessageBox::warning(this, QStringLiteral("NovaFX"), QStringLiteral("No pude abrir el instalador."));
		return;
	}
	emit cerrarObsSolicitado();
}
