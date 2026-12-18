#include "phonesecurity.h"

#include <QJniEnvironment>
#include <QJniObject>

#include <sys/prctl.h>
#include <sys/resource.h>

namespace PhoneSecurity {

namespace {

const char CLIPBOARD_CLASS[] = "com/nthdimtech/SignetClipboard";

void copy(const QString &text, bool secret)
{
	QJniObject jtext = QJniObject::fromString(text);
	QJniObject::callStaticMethod<void>(CLIPBOARD_CLASS, "copy", "(Ljava/lang/String;ZI)V",
					   jtext.object<jstring>(), (jboolean)secret,
					   (jint)(secret ? clipboardClearSeconds * 1000 : 0));
	QJniEnvironment env;
	if (env->ExceptionCheck()) {
		env->ExceptionClear();
	}
}

} // namespace

void copyText(const QString &text)
{
	copy(text, false);
}

void copySecret(const QString &text)
{
	copy(text, true);
}

void clearClipboard()
{
	QJniObject::callStaticMethod<void>(CLIPBOARD_CLASS, "clearSecret", "()V");
	QJniEnvironment env;
	if (env->ExceptionCheck()) {
		env->ExceptionClear();
	}
}

void disableCrashDumps()
{
	struct rlimit limit;
	limit.rlim_cur = 0;
	limit.rlim_max = 0;
	setrlimit(RLIMIT_CORE, &limit);
	// Also stops other programs from reading the app's memory with a
	// debugger.
	prctl(PR_SET_DUMPABLE, 0, 0, 0, 0);
}

} // namespace PhoneSecurity
