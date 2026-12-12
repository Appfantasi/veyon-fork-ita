#include "AppBlockerPlugin.h"
#include "VeyonServerInterface.h"
#include "VeyonWorkerInterface.h"
#include "FeatureWorkerManager.h"
#include "AppBlockerDialog.h"

#include <QProcess>
#include <QSettings>

AppBlockerPlugin::AppBlockerPlugin(QObject* parent) :
	QObject(parent),
	m_appBlockerFeature(QStringLiteral("AppBlocker"),
		Feature::Flag::Action | Feature::Flag::AllComponents,
		uid(), Feature::Uid(),
		tr("Chiudi applicazioni selezionate"), {},
		tr("Chiude periodicamente i processi indicati sui computer selezionati."),
		QStringLiteral(":/core/toast-error.png")),
	m_features({m_appBlockerFeature})
{
	connect(&m_killTimer, &QTimer::timeout, this, &AppBlockerPlugin::killBlockedApps);
}

AppBlockerPlugin::~AppBlockerPlugin()
{
	m_killTimer.stop();
}

bool AppBlockerPlugin::controlFeature(Feature::Uid featureUid, Operation operation,
		const QVariantMap& arguments,
		const ComputerControlInterfaceList& computerControlInterfaces)
{
	Q_UNUSED(arguments);
	if (featureUid != m_appBlockerFeature.uid())
		return false;

	if (operation == Operation::Start) {
		AppBlockerDialog dialog(nullptr);
		if (dialog.exec() == QDialog::Accepted) {
			const QStringList apps = dialog.getBlockedApps();
			FeatureMessage msg(featureUid, AppBlockerCommand::UpdateBlacklist);
			msg.addArgument(AppBlockerArgument::AppList, QVariant::fromValue(apps));
			sendFeatureMessage(msg, computerControlInterfaces);
		}
		return true;
	}

	if (operation == Operation::Stop) {
		FeatureMessage msg(featureUid, AppBlockerCommand::StopBlocking);
		sendFeatureMessage(msg, computerControlInterfaces);
		return true;
	}

	return false;
}

bool AppBlockerPlugin::handleFeatureMessage(VeyonServerInterface& server,
		const MessageContext& messageContext, const FeatureMessage& message)
{
	Q_UNUSED(messageContext);
	if (message.featureUid() != m_appBlockerFeature.uid())
		return false;

	server.featureWorkerManager().sendMessageToUnmanagedSessionWorker(message);
	return true;
}

bool AppBlockerPlugin::handleFeatureMessage(VeyonWorkerInterface& worker,
		const FeatureMessage& message)
{
	Q_UNUSED(worker);
	if (message.featureUid() != m_appBlockerFeature.uid())
		return false;

	switch (message.command<AppBlockerCommand>()) {
	case AppBlockerCommand::UpdateBlacklist: {
		const QStringList apps = message.argument(AppBlockerArgument::AppList).toStringList();
		QSettings settings("VeyonCommunity", "AppBlocker_Worker");
		settings.setValue("Blacklist", apps);
		settings.sync();
		loadWorkerBlacklist();
		return true;
	}
	case AppBlockerCommand::StopBlocking:
		clearWorkerBlacklist();
		return true;
	}

	return false;
}

void AppBlockerPlugin::startWorker(VeyonWorkerInterface& worker)
{
	Q_UNUSED(worker);
	loadWorkerBlacklist();
}

void AppBlockerPlugin::loadWorkerBlacklist()
{
	QSettings settings("VeyonCommunity", "AppBlocker_Worker");
	m_blockedApps = settings.value("Blacklist").toStringList();

	for (QString& app : m_blockedApps)
		app = app.trimmed();
	m_blockedApps.removeAll(QString());

	if (m_blockedApps.isEmpty())
		m_killTimer.stop();
	else if (!m_killTimer.isActive())
		m_killTimer.start(1000);
}

void AppBlockerPlugin::clearWorkerBlacklist()
{
	m_killTimer.stop();
	m_blockedApps.clear();

	QSettings settings("VeyonCommunity", "AppBlocker_Worker");
	settings.remove("Blacklist");
	settings.sync();
}

void AppBlockerPlugin::killBlockedApps()
{
#ifdef Q_OS_WIN
	for (const QString& app : m_blockedApps)
		QProcess::execute("taskkill", {"/F", "/IM", app});
#else
	for (const QString& app : m_blockedApps)
		QProcess::execute("killall", {"-9", app});
#endif
}
