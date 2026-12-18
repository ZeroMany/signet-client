#ifndef KEYBOARDLAYOUTTESTER_H
#define KEYBOARDLAYOUTTESTER_H

#include "signetapplication.h"
#include "paneldialog.h"

extern "C" {
#include "signetdev/host/signetdev.h"
}

#include <QHash>
#include <QTimer>
#include <QInputMethodEvent>

class QLabel;
class QProgressBar;

//
// The keys of a keyboard, four times: on their own, with Shift, with
// Right Alt (AltGr) and with both. Each key shows the character it makes
// on this computer; the key being checked has an accent outline.
//
class KeyboardMap : public QWidget
{
	Q_OBJECT
public:
	enum Layer { Plain = 0, Shift = 1, RightAlt = 2, ShiftRightAlt = 3 };
	explicit KeyboardMap(QWidget *parent = nullptr);
	void clear();
	void setKey(int layer, int row, int column, const QString &text);
	void setCurrent(int layer, int row, int column);
	void clearCurrent();
	// Draws only the two layers without Right Alt, when this computer
	// uses Right Alt as a plain modifier.
	void setShowRightAlt(bool show);
	QSize sizeHint() const override;
	QSize minimumSizeHint() const override;
	bool hasHeightForWidth() const override
	{
		return true;
	}
	int heightForWidth(int width) const override;
protected:
	void paintEvent(QPaintEvent *event) override;
private:
	static int keyOf(int layer, int row, int column)
	{
		return layer * 1000 + row * 20 + column;
	}
	int columnsFor(int width) const;
	int layerHeight(qreal keySize) const;
	qreal keySizeFor(int width) const;
	QHash<int, QString> m_keys;
	int m_current;
	bool m_showRightAlt;
};

class KeyboardLayoutTester : public PanelDialog
{
	Q_OBJECT
	QTimer m_keyTimer;

	struct scancodeInfo {
		int code;
		int column;
		int row;
	};

	static scancodeInfo s_scancodeSequence[];
	int m_scancodeNumChecking;
	int m_modifierChecking;
	QVector<struct signetdev_key> m_layout;
	QVector<struct signetdev_key> m_prevLayout;
	void typeKey();
	int m_signetdevToken;
	bool m_canStartTest;
	bool m_testing;

	ThemeButton *m_configureButton;
	ThemeButton *m_resetButton;

	KeyboardMap *m_map;
	QLabel *m_status;
	QLabel *m_progressLabel;
	QProgressBar *m_progress;
	int m_keysChecked;
	void doStartTest();
	void showCurrentLayout();
	void typeNextKey();
	void inputMethodEvent(QInputMethodEvent *event) override;
	void keyPressEvent(QKeyEvent *event) override;
	void charactersTyped(QString t);
	int m_timeoutCount;
	QVector<signetdev_phy_key> m_keysEmitted;
	QVector<signetdev_phy_key> m_deadKeys;
	bool m_skipGeneratingRAlt;
	bool m_keysTyped;
	bool m_keyRecieved;
	bool m_applyOnClose;
	bool m_closingSent;
	void focusInEvent(QFocusEvent* e) override;
	void testInterrupted();
	void setStatus(const QString &text, const QColor &color);
	void showIdleStatus();
	int keysToCheck() const;
	void updateProgress();
	static int layerFor(int modifier);
public:
	explicit KeyboardLayoutTester(const QVector<struct signetdev_key> &currentLayout, QWidget *parent = 0);
	const QVector<struct signetdev_key> &getLayout()
	{
		return m_prevLayout;
	}
	void startTest();
	void stopTest();
	void done(int r) override;
signals:
	void closing(bool applyChanges);
	void applyChanges();
public slots:
	void signetdevCmdResp(signetdevCmdRespInfo info);
	void pressTimeout();
	void configure();
	void prepareToTest();
	void apply();
	void reset();
	void applicationStateChanged(Qt::ApplicationState state);
	void focusWindowChanged(QWindow *);
private slots:
	void warningFinished(int rc);
};

#endif // KEYBOARDLAYOUTTESTER_H
