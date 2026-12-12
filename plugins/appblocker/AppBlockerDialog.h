#pragma once

#include <QDialog>
#include <QListWidget>
#include <QLineEdit>
#include <QPushButton>
#include <QStringList>

class AppBlockerDialog : public QDialog
{
	Q_OBJECT
public:
	explicit AppBlockerDialog(QWidget* parent = nullptr);
	~AppBlockerDialog() override = default;

	QStringList getBlockedApps() const;

private Q_SLOTS:
	void addApp();
	void removeApp();
	void applySettings();

private:
	void loadSettings();

	QListWidget* m_listWidget = nullptr;
	QLineEdit* m_appInput = nullptr;
	QPushButton* m_addButton = nullptr;
	QPushButton* m_removeButton = nullptr;
	QPushButton* m_applyButton = nullptr;
};
