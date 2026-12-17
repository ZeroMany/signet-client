#ifndef ABOUT_H
#define ABOUT_H

#include "paneldialog.h"

class QVBoxLayout;

//
// About Signet: the client's version and release date, and the firmware
// it's made for and the one on the connected Signet.
//
class About : public PanelDialog
{
	Q_OBJECT
public:
	About(bool connectedDevice, QWidget *parent);
private:
	void addRow(QVBoxLayout *rows, const QString &name, const QString &value, bool divider);
};

#endif // ABOUT_H
