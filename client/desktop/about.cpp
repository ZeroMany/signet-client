#include "about.h"

#include <QDate>
#include <QDebug>
#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

#include "pagewidgets.h"
#include "signetapplication.h"
#include "theme.h"

//Remove this to display git revision in about window
#undef GITVERSION

using namespace PageUi;

static QString versionOf(int major, int minor, int step)
{
	return QString("%1.%2.%3").arg(major).arg(minor).arg(step);
}

About::About(bool connectedDevice, QWidget *parent) :
	PanelDialog("About Signet", "info", "The Signet app for this computer.", parent)
{
	setWindowModality(Qt::WindowModal);
	setWindowTitle("About Signet");

	SignetApplication *app = SignetApplication::get();
	QDate date = app->getReleaseDate();
	int firmwareMajVer, firmwareMinVer, firmwareStepVer;
	int deviceFirwmareMajVer, deviceFirwmareMinVer, deviceFirwmareStepVer;
	app->getFirmwareVersion(firmwareMajVer, firmwareMinVer, firmwareStepVer);
	app->getConnectedFirmwareVersion(deviceFirwmareMajVer, deviceFirwmareMinVer, deviceFirwmareStepVer);

	QString versionString = SignetApplication::versionText();
#ifdef GITVERSION
	versionString += " g:" + QString(GITVERSION);
	qDebug() << "VERSION: " << versionString;
#endif

	QVBoxLayout *rows = new QVBoxLayout();
	rows->setSpacing(0);
	bool showNumbers = SignetApplication::versionText() != SignetApplication::versionNumbers();
	addRow(rows, "Version", versionString, true);
	if (showNumbers) {
		addRow(rows, "Version number", SignetApplication::versionNumbers(), true);
	}
	addRow(rows, "Released", QLocale().toString(date, QLocale::LongFormat), true);
	addRow(rows, "Made for firmware", versionOf(firmwareMajVer, firmwareMinVer, firmwareStepVer),
	       connectedDevice);
	if (connectedDevice) {
		addRow(rows, "Firmware on your Signet",
		       versionOf(deviceFirwmareMajVer, deviceFirwmareMinVer, deviceFirwmareStepVer), false);
	}
	body()->addLayout(rows);

	cancelButton()->setText("Close");
	finish(480, 400, 340);
	cancelButton()->setFocus();
}

void About::addRow(QVBoxLayout *rows, const QString &name, const QString &value, bool divider)
{
	SettingRow *row = new SettingRow(divider);
	QHBoxLayout *hl = new QHBoxLayout(row);
	hl->setContentsMargins(0, Theme::px(10), 0, Theme::px(10));
	hl->setSpacing(Theme::px(12));
	hl->addWidget(makeLabel(name, 13, 400, Theme::colors().textSoft, false));
	hl->addStretch(1);
	QLabel *v = makeLabel(value, 13, 600, Theme::colors().text, false);
	v->setTextInteractionFlags(Qt::TextSelectableByMouse);
	hl->addWidget(v);
	rows->addWidget(row);
}
