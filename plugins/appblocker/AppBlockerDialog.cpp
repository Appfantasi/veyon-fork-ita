#include "AppBlockerDialog.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QSettings>
#include <QVBoxLayout>

AppBlockerDialog::AppBlockerDialog(QWidget* parent) : QDialog(parent)
{
	setWindowTitle(tr("Gestione applicazioni da chiudere"));
	resize(440, 360);

	auto* mainLayout = new QVBoxLayout(this);
	mainLayout->addWidget(new QLabel(
		tr("Inserisci il nome del file eseguibile (ad esempio chrome.exe). "
		   "L'azione chiude i processi rilevati; non impedisce in modo preventivo l'avvio del programma."),
		this));

	m_listWidget = new QListWidget(this);
	mainLayout->addWidget(m_listWidget);

	auto* inputLayout = new QHBoxLayout();
	m_appInput = new QLineEdit(this);
	m_appInput->setPlaceholderText(tr("Nome applicazione, ad esempio chrome.exe"));
	m_addButton = new QPushButton(tr("Aggiungi"), this);
	inputLayout->addWidget(m_appInput);
	inputLayout->addWidget(m_addButton);
	mainLayout->addLayout(inputLayout);

	auto* actionLayout = new QHBoxLayout();
	m_removeButton = new QPushButton(tr("Rimuovi selezionata"), this);
	m_applyButton = new QPushButton(tr("Applica e chiudi"), this);
	actionLayout->addWidget(m_removeButton);
	actionLayout->addStretch();
	actionLayout->addWidget(m_applyButton);
	mainLayout->addLayout(actionLayout);

	connect(m_addButton, &QPushButton::clicked, this, &AppBlockerDialog::addApp);
	connect(m_removeButton, &QPushButton::clicked, this, &AppBlockerDialog::removeApp);
	connect(m_applyButton, &QPushButton::clicked, this, &AppBlockerDialog::applySettings);
	connect(m_appInput, &QLineEdit::returnPressed, this, &AppBlockerDialog::addApp);

	loadSettings();
}

void AppBlockerDialog::loadSettings()
{
	QSettings settings("VeyonCommunity", "AppBlocker");
	m_listWidget->addItems(settings.value("Blacklist").toStringList());
}

void AppBlockerDialog::addApp()
{
	QString app = m_appInput->text().trimmed();
	if (app.isEmpty())
		return;

	if (app.contains('/') || app.contains('\\') || app.contains('*') ||
		app.contains('?') || app.contains(',') || app.contains(';')) {
		QMessageBox::warning(this, tr("Nome non valido"),
			tr("Inserisci solo il nome del file eseguibile, senza percorso o caratteri jolly."));
		return;
	}

	if (!app.endsWith(".exe", Qt::CaseInsensitive))
		app += ".exe";

	for (int i = 0; i < m_listWidget->count(); ++i) {
		if (m_listWidget->item(i)->text().compare(app, Qt::CaseInsensitive) == 0) {
			QMessageBox::information(this, tr("Applicazione già presente"),
				tr("Questa applicazione è già nell'elenco."));
			return;
		}
	}

	m_listWidget->addItem(app);
	m_appInput->clear();
}

void AppBlockerDialog::removeApp()
{
	const auto items = m_listWidget->selectedItems();
	for (auto* item : items)
		delete m_listWidget->takeItem(m_listWidget->row(item));
}

void AppBlockerDialog::applySettings()
{
	QSettings settings("VeyonCommunity", "AppBlocker");
	settings.setValue("Blacklist", getBlockedApps());
	settings.sync();
	accept();
}

QStringList AppBlockerDialog::getBlockedApps() const
{
	QStringList apps;
	for (int i = 0; i < m_listWidget->count(); ++i)
		apps.append(m_listWidget->item(i)->text());
	return apps;
}
