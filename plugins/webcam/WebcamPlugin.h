#pragma once

#include "FeatureProviderInterface.h"

#include <QPointer>

class QDialog;

class WebcamPlugin final : public QObject,
                           public FeatureProviderInterface,
                           public PluginInterface
{
	Q_OBJECT
	Q_PLUGIN_METADATA(IID PluginInterface_iid)
	Q_INTERFACES(FeatureProviderInterface PluginInterface)

public:
	explicit WebcamPlugin(QObject* parent = nullptr);
	~WebcamPlugin() override;

	Plugin::Uid uid() const override
	{
		return Plugin::Uid{QStringLiteral("c61d4e5e-2ad0-4b0d-9f2d-7a8e1c4f63b2")};
	}

	QVersionNumber version() const override { return QVersionNumber(1, 0); }
	QString name() const override { return QStringLiteral("webcam"); }
	QString description() const override { return tr("Webcam docente in diretta"); }
	QString vendor() const override { return QStringLiteral("Veyon Plus"); }
	QString copyright() const override { return QStringLiteral("Veyon Plus"); }

	const FeatureList& featureList() const override { return m_features; }

	bool controlFeature(Feature::Uid featureUid,
						Operation operation,
						const QVariantMap& arguments,
						const ComputerControlInterfaceList& computerControlInterfaces) override;

private:
	const Feature m_webcamFeature;
	const FeatureList m_features;
	QPointer<QDialog> m_dialog;
};
