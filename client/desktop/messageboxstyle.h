#ifndef MESSAGEBOXSTYLE_H
#define MESSAGEBOXSTYLE_H

class QApplication;
class QMessageBox;

//
// The look of every QMessageBox in the app (errors, warnings, questions
// and "it worked" notes), so they match the new windows: the panel color,
// an icon in a tinted tile, and rounded buttons with the main one in the
// accent color. The colors and buttons come from the app's style sheet
// (Theme::apply); this adds the icon tile and the spacing as each box is
// shown, so no call site has to change.
//
namespace MessageBoxStyle {
// Watches for message boxes being shown. Call once, after Theme::apply.
void install(QApplication *app);
// Restyles one box now.
void apply(QMessageBox *box);
}

#endif // MESSAGEBOXSTYLE_H
