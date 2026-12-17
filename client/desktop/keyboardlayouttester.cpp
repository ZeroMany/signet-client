#include "keyboardlayouttester.h"
#include "signetapplication.h"
#include "theme.h"

#include <QKeyEvent>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QProgressBar>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

#define X11_COMPARE_MODMAP 1

#ifdef Q_OS_LINUX
#include <QGuiApplication>
#include <X11/Xlib.h>
#define XK_MISCELLANY
#include <X11/keysymdef.h>
#endif

//Scancodes to test and their row/column position on most keyboards
//Comments indicate expected key for an en/US keyboard layout
KeyboardLayoutTester::scancodeInfo KeyboardLayoutTester::s_scancodeSequence[] = {
	{4 /*a*/, 2, 3},
	{5 /*b*/, 6, 4},
	{6 /*c*/, 4, 4},
	{7 /*d*/, 4, 3},
	{8 /*e*/, 4, 2},

	{9 /*f*/, 5, 3},
	{10 /*g*/, 6, 3},
    {11 /*h*/, 7, 3},
	{12 /*i*/, 9, 2},
	{13 /*j*/, 8, 3},

	{14 /*k*/, 9, 3},
	{15 /*l*/, 10, 3},
	{16 /*m*/, 8, 4},
	{17 /*n*/, 7, 4},
	{18 /*o*/, 10, 2},

	{19 /*p*/, 11, 2},
	{20 /*q*/, 2, 2},
	{21 /*r*/, 5, 2},
	{22 /*s*/, 3, 3},
	{23 /*t*/, 6, 2},

	{24 /*u*/, 8, 2},
	{25 /*v*/, 5, 4},
	{26 /*w*/, 3, 2},
	{27 /*x*/, 3, 4},
	{28 /*y*/, 7, 2},

	{29 /*z*/, 2, 4},
	{30 /*1*/, 2, 1},
	{31 /*2*/, 3, 1},
	{32 /*3*/, 4, 1},
	{33 /*4*/, 5, 1},

	{34 /*5*/, 6, 1},
	{35 /*6*/, 7, 1},
	{36 /*7*/, 8, 1},
	{37 /*8*/, 9, 1},
	{38 /*9*/,10, 1},

	{39 /*0*/,11, 1},
#if 0
	{40 /*enter*/, 14, 3},
	{43 /*tab*/, 1, 2},
#endif

#if !defined(Q_OS_WIN32)
	{44 /*space*/, 3, 5},
#endif
	{45 /* -_ */, 12, 1},
	{46 /* =+ */, 13, 1},
	{47 /* [{ */, 12, 2},
	{48 /* ]} */, 13, 2},

	{49 /* \| */, 14, 2},

	{51 /* ;: */, 11, 3},
	{52 /* '" */, 12, 3},
	{53 /* `~ */, 1, 1},
	{54 /* ,< */, 9, 4},

	{55 /* .> */, 10, 4},
	{56 /* /? */, 11, 4},

	{50 /* non-us */, 13, 3},
	{100 /* non-us */, 1, 4},

	{0, 0, 0} //This zero value marks the end of the sequence
};

//
// KeyboardMap
//

namespace {

struct KeyPlace {
	int row;
	int column;
};

// Where the keys the test checks sit, by the row and column numbers of
// the table above.
const KeyPlace s_places[] = {
	{1, 1}, {1, 2}, {1, 3}, {1, 4}, {1, 5}, {1, 6}, {1, 7}, {1, 8}, {1, 9}, {1, 10}, {1, 11}, {1, 12}, {1, 13},
	{2, 2}, {2, 3}, {2, 4}, {2, 5}, {2, 6}, {2, 7}, {2, 8}, {2, 9}, {2, 10}, {2, 11}, {2, 12}, {2, 13}, {2, 14},
	{3, 2}, {3, 3}, {3, 4}, {3, 5}, {3, 6}, {3, 7}, {3, 8}, {3, 9}, {3, 10}, {3, 11}, {3, 12}, {3, 13},
	{4, 1}, {4, 2}, {4, 3}, {4, 4}, {4, 5}, {4, 6}, {4, 7}, {4, 8}, {4, 9}, {4, 10}, {4, 11},
	{5, 3}
};

// How far each row starts from the left, in keys, like a real keyboard
// (Tab, Caps Lock and Shift are wider than a key).
const qreal s_rowOffset[] = { 0, 0, 0.5, 0.75, 1.25, 0 };
const qreal s_keyboardWidth = 14.5; // in keys
const qreal s_spaceLeft = 3.75;
const qreal s_spaceWidth = 6.25;
const int s_layerGap = 20;
const int s_titleHeight = 24;

const char *layerTitle(int layer)
{
	switch (layer) {
	case KeyboardMap::Shift:
		return "With Shift";
	case KeyboardMap::RightAlt:
		return "With Right Alt (AltGr)";
	case KeyboardMap::ShiftRightAlt:
		return "With Shift and Right Alt";
	default:
		return "On their own";
	}
}

}

KeyboardMap::KeyboardMap(QWidget *parent) :
	QWidget(parent),
	m_current(-1),
	m_showRightAlt(true)
{
	QSizePolicy sp(QSizePolicy::Expanding, QSizePolicy::Preferred);
	sp.setHeightForWidth(true);
	setSizePolicy(sp);
	setFocusPolicy(Qt::NoFocus);
	setAccessibleName("The characters each key makes on this computer");
	connect(Theme::Notifier::get(), SIGNAL(changed()), this, SLOT(update()));
}

void KeyboardMap::clear()
{
	m_keys.clear();
	m_current = -1;
	update();
}

void KeyboardMap::setKey(int layer, int row, int column, const QString &text)
{
	m_keys.insert(keyOf(layer, row, column), text);
	update();
}

void KeyboardMap::setCurrent(int layer, int row, int column)
{
	m_current = keyOf(layer, row, column);
	update();
}

void KeyboardMap::clearCurrent()
{
	m_current = -1;
	update();
}

void KeyboardMap::setShowRightAlt(bool show)
{
	m_showRightAlt = show;
	updateGeometry();
	update();
}

int KeyboardMap::columnsFor(int width) const
{
	return width >= Theme::px(2 * 22 * s_keyboardWidth + s_layerGap) ? 2 : 1;
}

qreal KeyboardMap::keySizeFor(int width) const
{
	int columns = columnsFor(width);
	qreal layerWidth = (width - (columns - 1) * Theme::px(s_layerGap)) / qreal(columns);
	return qMin(layerWidth / s_keyboardWidth, qreal(Theme::px(34)));
}

int KeyboardMap::layerHeight(qreal keySize) const
{
	return Theme::px(s_titleHeight) + qRound(5 * keySize);
}

int KeyboardMap::heightForWidth(int width) const
{
	int layers = m_showRightAlt ? 4 : 2;
	int columns = columnsFor(width);
	int rows = (layers + columns - 1) / columns;
	return rows * layerHeight(keySizeFor(width)) + (rows - 1) * Theme::px(s_layerGap);
}

QSize KeyboardMap::sizeHint() const
{
	int w = Theme::px(800);
	return QSize(w, heightForWidth(w));
}

QSize KeyboardMap::minimumSizeHint() const
{
	// Narrow enough for two keyboards side by side.
	int w = Theme::px(2 * 22 * s_keyboardWidth + s_layerGap);
	return QSize(w, heightForWidth(w));
}

void KeyboardMap::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	const Theme::Palette &c = Theme::colors();
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);

	int layers = m_showRightAlt ? 4 : 2;
	int columns = columnsFor(width());
	qreal key = keySizeFor(width());
	qreal layerWidth = key * s_keyboardWidth;
	qreal gap = qMax(qreal(2), key * 0.12);
	qreal radius = qMax(qreal(3), key * 0.2);
	QFont titleFont = Theme::font(12, QFont::DemiBold);
	QFont keyFont = Theme::font(qBound(11.0, key / Theme::scale() * 0.42, 15.0), QFont::DemiBold);
	QFont spaceFont = Theme::font(11);

	for (int layer = 0; layer < layers; layer++) {
		int shown = layer;
		qreal x0 = (layer % columns) * (layerWidth + Theme::px(s_layerGap));
		qreal y0 = (layer / columns) * (layerHeight(key) + Theme::px(s_layerGap));
		p.setFont(titleFont);
		p.setPen(c.textSoft);
		p.drawText(QRectF(x0, y0, layerWidth, Theme::px(s_titleHeight) - Theme::px(6)),
			   Qt::AlignLeft | Qt::AlignVCenter, layerTitle(shown));
		qreal top = y0 + Theme::px(s_titleHeight);

		for (const KeyPlace &place : s_places) {
			qreal x = x0 + (s_rowOffset[place.row] + place.column - 1) * key;
			qreal w = key;
			if (place.row == 5) {
				x = x0 + s_spaceLeft * key;
				w = s_spaceWidth * key;
			}
			QRectF r(x + gap / 2, top + (place.row - 1) * key + gap / 2, w - gap, key - gap);
			int id = keyOf(shown, place.row, place.column);
			auto it = m_keys.constFind(id);
			bool has = it != m_keys.constEnd() && !it->isEmpty();
			bool current = (id == m_current);
			p.setBrush(has ? c.field : c.inset);
			if (current) {
				p.setPen(QPen(Theme::accent(), Theme::px(2)));
			} else {
				p.setPen(QPen(has ? c.fieldBorder : c.inset, 1));
			}
			p.drawRoundedRect(r, radius, radius);
			if (place.row == 5) {
				p.setFont(spaceFont);
				p.setPen(has ? c.textSoft : c.textFaint);
				p.drawText(r, Qt::AlignCenter, "space");
			} else if (has) {
				p.setFont(keyFont);
				p.setPen(c.text);
				p.drawText(r, Qt::AlignCenter, *it);
			}
		}
	}
}

//
// KeyboardLayoutTester
//

int KeyboardLayoutTester::layerFor(int modifier)
{
	int layer = KeyboardMap::Plain;
	if (modifier & 2) {
		layer |= KeyboardMap::Shift;
	}
	if (modifier & 0x40) {
		layer |= KeyboardMap::RightAlt;
	}
	return layer;
}

int KeyboardLayoutTester::keysToCheck() const
{
	int n = 0;
	while (s_scancodeSequence[n].code) {
		n++;
	}
	return n * (m_skipGeneratingRAlt ? 2 : 4);
}

void KeyboardLayoutTester::updateProgress()
{
	int total = qMax(1, keysToCheck());
	m_progress->setValue(qBound(0, 100 * m_keysChecked / total, 100));
}

void KeyboardLayoutTester::setStatus(const QString &text, const QColor &color)
{
	m_status->setText(text);
	Theme::styleLabel(m_status, 13, 500, color);
	m_status->setVisible(!text.isEmpty());
}

void KeyboardLayoutTester::showIdleStatus()
{
	setStatus("These are the characters Signet types now. To check them against this computer\u2019s "
		  "layout, press Start.", Theme::colors().textSoft);
}

void KeyboardLayoutTester::configure()
{
#if defined(Q_OS_LINUX) && X11_COMPARE_MODMAP
	// The X display Qt is using (none under Wayland without XWayland).
	auto *x11 = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
	Display *d = x11 ? x11->display() : nullptr;
	m_skipGeneratingRAlt = false;
	if (d) {
		int minKeycode;
		int maxKeycode;
		int keySymsPerKeyCode;
		XDisplayKeycodes(d, &minKeycode, &maxKeycode);
		KeySym *mapping = XGetKeyboardMapping(d, minKeycode, maxKeycode - minKeycode + 1, &keySymsPerKeyCode);

		int rightAltCode = 0;

		m_skipGeneratingRAlt = false;

		for (int i = 0; i <= (maxKeycode - minKeycode + 1); i++) {
			for (int j = 0; j < keySymsPerKeyCode; j++) {
				int k = keySymsPerKeyCode * i + j;
				if (mapping[k] == XK_Alt_R) {
					rightAltCode = i + minKeycode;
					break;
				}
			}
		}
		XFree(mapping);

		if (rightAltCode) {
			//Don't generate R-Alt if it acts as a modifier
			XModifierKeymap *map = XGetModifierMapping(d);
			for (int i = 0; i < 8; i++) {
				for (int j = 0; j < map->max_keypermod; j++) {
					int k = map->max_keypermod * i + j;
					if (map->modifiermap[k] == rightAltCode) {
						m_skipGeneratingRAlt = true;
					}
				}
			}
			XFree(map);
		}
	}
#endif
	QMessageBox *msg = new QMessageBox(QMessageBox::Warning, "Keyboard layout",
					   "Leave the mouse and keyboard alone until it\u2019s done",
					   QMessageBox::Ok | QMessageBox::Cancel, this);
	msg->setInformativeText("Signet now presses each key and watches what this computer types. "
				"Using the mouse or keyboard while it runs can mix up the result. "
				"It takes about a minute.");
	msg->button(QMessageBox::Ok)->setText("Start");
	msg->button(QMessageBox::Cancel)->setText("Not now");
	msg->setDefaultButton(QMessageBox::Ok);
	msg->setWindowModality(Qt::WindowModal);
	msg->setAttribute(Qt::WA_DeleteOnClose);
	connect(msg, SIGNAL(finished(int)), this, SLOT(warningFinished(int)));
	msg->show();
}

void KeyboardLayoutTester::warningFinished(int rc)
{
	if (rc == QMessageBox::Ok) {
		// Once the popup is gone, so the keys reach this window.
		QTimer::singleShot(0, this, SLOT(prepareToTest()));
	}
}

void KeyboardLayoutTester::prepareToTest()
{
	activateWindow();
	raise();
	setFocus();
	startTest();
}

void KeyboardLayoutTester::apply()
{
	m_prevLayout = m_layout;
	primaryButton()->setEnabled(false);
	m_resetButton->setEnabled(false);
	m_applyOnClose = true;
	accept();
}

void KeyboardLayoutTester::reset()
{
	primaryButton()->setEnabled(false);
	m_resetButton->setEnabled(false);
	m_layout = m_prevLayout;
	showCurrentLayout();
	showIdleStatus();
}

void KeyboardLayoutTester::applicationStateChanged(Qt::ApplicationState state)
{
	if (m_testing && state != Qt::ApplicationActive) {
		testInterrupted();
	}
}

void KeyboardLayoutTester::focusWindowChanged(QWindow *w)
{
	if (m_testing && w != windowHandle()) {
		testInterrupted();
	}
}

void KeyboardLayoutTester::testInterrupted()
{
	stopTest();
	m_configureButton->setEnabled(true);
	primaryButton()->setEnabled(false);
	m_resetButton->setEnabled(false);
	m_layout = m_prevLayout;
	showCurrentLayout();
	setStatus("It stopped, because another window, the mouse or the keyboard got in the way. "
		  "Nothing changed. Press Start to try again.", Theme::colors().danger);
}

KeyboardLayoutTester::KeyboardLayoutTester(const QVector<struct signetdev_key> &currentLayout, QWidget *parent) :
	PanelDialog("Set up the keyboard layout", "keyboard",
		    "So the Signet types the right characters on this computer.", parent),
	m_scancodeNumChecking(-1),
	m_signetdevToken(-1),
	m_canStartTest(false),
	m_testing(false),
	m_keysChecked(0),
	m_timeoutCount(0),
	m_skipGeneratingRAlt(false),
	m_keysTyped(false),
	m_keyRecieved(false),
	m_applyOnClose(false),
	m_closingSent(false)
{
	setFocusPolicy(Qt::StrongFocus);
	setWindowTitle("Keyboard layout");
	setAttribute(Qt::WA_InputMethodEnabled, true);
	connect(SignetApplication::get(),
		SIGNAL(signetdevCmdResp(signetdevCmdRespInfo)),
		this,
		SLOT(signetdevCmdResp(signetdevCmdRespInfo)));
	connect(&m_keyTimer,
		SIGNAL(timeout()),
		this,
		SLOT(pressTimeout()));

	addText("The Signet types like a keyboard: it presses keys, and this computer decides which character "
		"each key makes. Start, and Signet presses every key on its own, with Shift and with Right Alt, "
		"and writes down what appears.");
	addSpacing(4);
	m_map = new KeyboardMap();
	body()->addWidget(m_map);
	addSpacing(4);
	m_status = addText(QString());
	m_status->setWordWrap(true);
	m_progress = addProgress("Keys checked", &m_progressLabel);
	m_progress->hide();
	m_progressLabel->hide();

	m_configureButton = addFooterButton("Start");
	m_resetButton = addFooterButton("Discard");
	m_resetButton->setToolTip("Show the layout Signet uses now again");
	setPrimary("Use this layout");
	primaryButton()->setEnabled(false);
	m_resetButton->setEnabled(false);
	m_configureButton->setFocusPolicy(Qt::TabFocus);
	m_resetButton->setFocusPolicy(Qt::TabFocus);
	primaryButton()->setFocusPolicy(Qt::TabFocus);
	cancelButton()->setFocusPolicy(Qt::TabFocus);

	connect(m_configureButton, SIGNAL(clicked()), this, SLOT(configure()));
	connect(primaryButton(), SIGNAL(clicked()), this, SLOT(apply()));
	connect(m_resetButton, SIGNAL(clicked()), this, SLOT(reset()));

	m_layout = currentLayout;
	m_prevLayout = currentLayout;

	connect(SignetApplication::get(), SIGNAL(applicationStateChanged(Qt::ApplicationState)),
		this, SLOT(applicationStateChanged(Qt::ApplicationState)));

	connect(SignetApplication::get(), SIGNAL(focusWindowChanged(QWindow*)),
		this, SLOT(focusWindowChanged(QWindow *)));

	showCurrentLayout();
	showIdleStatus();
	finish(860, 720, 560);
}

void KeyboardLayoutTester::done(int r)
{
	if (m_testing) {
		stopTest();
	}
	if (!m_closingSent) {
		m_closingSent = true;
		emit closing(m_applyOnClose);
	}
	PanelDialog::done(r);
}

void KeyboardLayoutTester::showCurrentLayout()
{
	m_map->clear();
	for (int i = 0; i < m_prevLayout.size(); i++) {
		const struct signetdev_key &k = m_prevLayout.at(i);
		int j = 0;
		while (s_scancodeSequence[j].code != k.phy_key[0].scancode
		       &&
		       s_scancodeSequence[j].code) {
			j++;
		}
		if (s_scancodeSequence[j].code == k.phy_key[0].scancode) {
			int row = s_scancodeSequence[j].row;
			int col = s_scancodeSequence[j].column;
			if (row && col) {
				m_map->setKey(layerFor(k.phy_key[0].modifier), row, col, QString(QChar((ushort)k.key)));
			}
		}
	}
}

void KeyboardLayoutTester::typeKey()
{
	signetdev_phy_key key;
	m_keysTyped = false;
	m_keyRecieved = false;
	key.modifier = m_modifierChecking;
	key.scancode = s_scancodeSequence[m_scancodeNumChecking].code;
	u8 codes[4] = {
		key.modifier,
		key.scancode,
		key.modifier,
		0
	};
	const scancodeInfo &info = s_scancodeSequence[m_scancodeNumChecking];
	if (info.row && info.column) {
		m_map->setCurrent(layerFor(m_modifierChecking), info.row, info.column);
	}
	m_keyTimer.start(100);
	m_keysEmitted.append(key);
	::signetdev_type_raw(NULL, &m_signetdevToken, codes, 2);
}

void KeyboardLayoutTester::startTest()
{
	m_canStartTest = true;
	m_configureButton->setEnabled(false);
	primaryButton()->setEnabled(false);
	m_resetButton->setEnabled(false);
	setStatus("Checking the keys. Leave the mouse and keyboard alone until it\u2019s done.",
		  Theme::colors().warning);
#ifdef Q_OS_MACOS
	//I haven't found a relaible way to check if the dialog
	//will recieve keyboard events. hasFocus() may be false
	//and stay false even if the dialog will recieve key
	//press events. startTest() is only called when we expect
	//the dialog to have focus so this can work until a reliable
	//technique is found.
	doStartTest();
#else
	if (hasFocus()) {
		doStartTest();
	}
#endif
}

void KeyboardLayoutTester::doStartTest()
{
	m_scancodeNumChecking = 0;
	m_modifierChecking = 0;
	m_testing = true;
	m_keysChecked = 0;
#if !defined(Q_OS_LINUX) || !X11_COMPARE_MODMAP
	m_skipGeneratingRAlt = false;
#endif
	m_layout.clear();
	signetdev_key k;
	k.key = '\t';
	k.phy_key[0].modifier = 0;
	k.phy_key[0].scancode = 43;
	k.phy_key[1].modifier = 0;
	k.phy_key[1].scancode = 0;
	m_layout.append(k);
	k.key = '\n';
	k.phy_key[0].modifier = 0;
	k.phy_key[0].scancode = 40;
	k.phy_key[1].modifier = 0;
	k.phy_key[1].scancode = 0;
	m_layout.append(k);
#if defined(Q_OS_WIN32)
	k.key = ' ';
	k.phy_key[0].modifier = 0;
	k.phy_key[0].scancode = 44;
	k.phy_key[1].modifier = 0;
	k.phy_key[1].scancode = 0;
	m_layout.append(k);
#endif

	m_map->clear();
	m_progressLabel->show();
	m_progress->show();
	updateProgress();
	typeKey();
}

void KeyboardLayoutTester::stopTest()
{
	m_canStartTest = false;
	m_testing = false;
	m_progress->hide();
	m_progressLabel->hide();
	m_map->clearCurrent();
	u8 codes[2] = {
		0,0
	};
	::signetdev_type_raw(NULL, &m_signetdevToken, codes, 1);
	m_keyTimer.stop();
}

void KeyboardLayoutTester::focusInEvent( QFocusEvent* e)
{
	e->accept();
	if (e->gotFocus() && !m_testing && m_canStartTest) {
		doStartTest();
	} else if (e->lostFocus() && m_testing) {
		testInterrupted();
	}
}

void KeyboardLayoutTester::inputMethodEvent(QInputMethodEvent *event)
{
	event->accept();
	if (event->commitString().size()) {
		if (m_keysEmitted.size()) {
			m_deadKeys.append(m_keysEmitted.at(0));
			charactersTyped(event->commitString());
		}
	}
}

void KeyboardLayoutTester::charactersTyped(QString t)
{
	if (!m_testing)
		return;

	if (t.size() == 0)
		return;

	if (t.size() != 1) {
		stopTest();
		return;
	} else {
		if (t.at(0) == ' ' && m_timeoutCount > 0)
			return;
	}

	signetdev_key k;
	k.key = t.data()[0].unicode();
	k.phy_key[0] = m_keysEmitted.at(0);
	if (m_keysEmitted.size() > 1) {
		k.phy_key[1] = m_keysEmitted[1];
	} else {
		k.phy_key[1].modifier = 0;
		k.phy_key[1].scancode = 0;
	}

	scancodeInfo &codeInfo = s_scancodeSequence[m_scancodeNumChecking];
	int row = codeInfo.row;
	int col = codeInfo.column;
	if (row && col) {
		m_map->setKey(layerFor(m_modifierChecking), row, col, t);
	}
	m_layout.push_back(k);
	m_keyRecieved = true;
	if (m_keysTyped && m_keyRecieved) {
		typeNextKey();
	}
}

void KeyboardLayoutTester::keyPressEvent(QKeyEvent *event)
{
	QString t = event->text();
	event->accept();
#if defined(Q_OS_WIN32) || (defined(Q_OS_LINUX) && X11_COMPARE_MODMAP)
	charactersTyped(t);
#else
	//TODO: this technique doesn't seem to work on all OS's
	if (!(event->modifiers() & Qt::AltModifier)) {
		charactersTyped(t);
	} else {
		m_skipGeneratingRAlt = true;
	}
#endif
}

void KeyboardLayoutTester::typeNextKey()
{
	if (m_testing) {
		m_keysEmitted.clear();
		m_timeoutCount = 0;
		m_keysChecked++;
		updateProgress();
		m_scancodeNumChecking++;
		if (!s_scancodeSequence[m_scancodeNumChecking].code ||
		    ((m_modifierChecking & 0x40) && m_skipGeneratingRAlt)) {
			m_scancodeNumChecking = 0;
			switch (m_modifierChecking) {
			case 0:
				m_modifierChecking = 2;
				break;
			case 2:
				if (m_skipGeneratingRAlt) {
					m_modifierChecking = 0;
				} else {
					m_modifierChecking = 0x40;
				}
				break;
			case 0x40:
				if (m_skipGeneratingRAlt) {
					m_modifierChecking = 0;
				} else {
					m_modifierChecking = 0x42;
				}
				break;
			case 0x42:
				m_modifierChecking = 0;
				break;
			}
			if (!m_modifierChecking) {
				stopTest();
				m_configureButton->setText("Start again");
				m_configureButton->setEnabled(true);
				primaryButton()->setEnabled(true);
				m_resetButton->setEnabled(true);
				setStatus("Done. Check that the keys look like your keyboard, then press Use this layout.",
					  Theme::colors().success);
				primaryButton()->setFocus();
			} else {
				typeKey();
			}
		} else {
			typeKey();
		}
	}
}

void KeyboardLayoutTester::pressTimeout()
{
	signetdev_phy_key key;
	key.modifier = 0;
	key.scancode = 44; //Space
	u8 codes[] = {
		key.modifier,
		key.scancode,
		key.modifier,
		0
	};
	m_timeoutCount++;

	if (m_timeoutCount < 2) {
		m_keysTyped = false;
		m_keyRecieved = false;
		m_keyTimer.start(100);
		m_keysEmitted.append(key);
		::signetdev_type_raw(NULL, &m_signetdevToken, codes, 2);
	} else {
		typeNextKey();
	}
}

void KeyboardLayoutTester::signetdevCmdResp(signetdevCmdRespInfo info)
{
	if (info.token != m_signetdevToken)
		return;
	m_signetdevToken = -1;
	switch (info.cmd) {
	case SIGNETDEV_CMD_TYPE:
		m_keysTyped = true;
		if (m_keysTyped && m_keyRecieved) {
			typeNextKey();
		}
		break;
	}
}
