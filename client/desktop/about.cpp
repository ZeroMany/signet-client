#include "about.h"

#include <QVBoxLayout>
#include <QPushButton>
#include <QLabel>
#include <QDebug>

#include "signetapplication.h"

#include "style.h"

//Remove this to display git revision in about window
#undef GITVERSION

About::About(bool connectedDevice, QWidget *parent):
	QDialog(parent)
{
	setWindowModality(Qt::WindowModal);
	setWindowTitle("About Signet");
	QHBoxLayout *top = new QHBoxLayout();
	QLabel *graphic = new QLabel();
	graphic->setMargin(5);
	graphic->setPixmap(QPixmap(":/images/signet.png"));
	graphic->setScaledContents(true);
	graphic->setFixedSize(128, 128);
	graphic->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
	graphic->setAlignment(Qt::AlignLeft);
	top->addWidget(graphic);

	QVBoxLayout *right = new QVBoxLayout();
	top->addLayout(right);
	top->setAlignment(Qt::AlignTop);
	setLayout(top);

	SignetApplication *app = SignetApplication::get();

	QDate date = app->getReleaseDate();
	int firmwareMajVer, firmwareMinVer, firmwareStepVer;
	int deviceFirwmareMajVer, deviceFirwmareMinVer, deviceFirwmareStepVer;
	app->getFirmwareVersion(firmwareMajVer, firmwareMinVer,firmwareStepVer);
	app->getConnectedFirmwareVersion(deviceFirwmareMajVer, deviceFirwmareMinVer, deviceFirwmareStepVer);

	QString versionString = QString("Signet client ") + SignetApplication::versionText();

#ifdef GITVERSION
	versionString += " g:" + QString(GITVERSION);
	qDebug() << "VERSION: " << versionString;
#endif

	QLabel *title = new emphasisText(versionString);

	QLabel *releaseDate = new genericText(QString("Released ") +
					 date.toString());
	QLabel *versionNumbers = nullptr;
	if (SignetApplication::versionText() != SignetApplication::versionNumbers()) {
		versionNumbers = new genericText(QString("Version number ") +
						 SignetApplication::versionNumbers());
	}

	QLabel *targetFirmware = new genericText(QString("Target firmware version ") +
					    QString::number(firmwareMajVer) + "." +
					    QString::number(firmwareMinVer) + "." +
					    QString::number(firmwareStepVer));

	right->addWidget(title);
	if (versionNumbers) {
		right->addWidget(versionNumbers);
	}
	right->addWidget(releaseDate);
	right->addWidget(targetFirmware);

	if (connectedDevice) {
		QLabel *deviceFirmware = new genericText(QString("Device firmware version ") +
						    QString::number(deviceFirwmareMajVer) + "." +
						    QString::number(deviceFirwmareMinVer) + "." +
						    QString::number(deviceFirwmareStepVer));
		right->addWidget(deviceFirmware);
	}

	QHBoxLayout *buttons = new QHBoxLayout();
	buttons->setAlignment(Qt::AlignBottom);
	QPushButton *closeButton = new QPushButton("Close");
	closeButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
	buttons->addWidget(closeButton);
	right->addLayout(buttons);
	connect(closeButton, SIGNAL(clicked(bool)), this, SLOT(close()));
}
