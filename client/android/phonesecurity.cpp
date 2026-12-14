#include "phonesecurity.h"

#include <QAndroidJniEnvironment>
#include <QAndroidJniObject>

#include <sys/prctl.h>
#include <sys/resource.h>

namespace PhoneSecurity {

namespace {

const char CLIPBOARD_CLASS[] = "com/nthdimtech/SignetClipboard";

void copy(const QString &text, bool secret)
{
	QAndroidJniObject jtext = QAndroidJniObject::fromString(text);
	QAndroidJniObject::callStaticMethod<void>(CLIPBOARD_CLASS, "copy", "(Ljava/lang/String;ZI)V",
						  jtext.object<jstring>(), (jboolean)secret,
						  (jint)(secret ? clipboardClearSeconds * 1000 : 0));
	QAndroidJniEnvironment env;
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
	QAndroidJniObject::callStaticMethod<void>(CLIPBOARD_CLASS, "clearSecret", "()V");
	QAndroidJniEnvironment env;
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
