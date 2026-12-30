/*
 * The Java side of the game: every method of JNINatives that the library
 * calls, plus the package signature lookup in getGL().
 */
#include <falso_jni/FalsoJNI.h>
#include <falso_jni/FalsoJNI_Impl.h>
#include <falso_jni/FalsoJNI_Logger.h>

#include <psp2/io/fcntl.h>
#include <stdio.h>
#include <string.h>

#include "game/audio.h"
#include "game/game.h"
#include "utils/logger.h"

// Signature.hashCode() of the certificate that signed the original 1.1.1 APK.
#define APK_SIGNATURE_HASH 0x29b34343

// "iCompany" in assets/circleConfig.conf. getGL() uses it to choose which
// signature to expect.
#define COMPANY_CODE 5

#define FAKE_OBJECT ((jobject)0x42424242)

static jobject bytes(const char *s) {
    jsize len = (jsize)strlen(s);
    JavaDynArray *a = jda_alloc(len ? len : 1, FIELD_TYPE_BYTE);
    if (!a) return NULL;
    memcpy(a->array, s, len);
    a->len = len;
    return (jobject)a;
}

// Returned strings/arrays are "local references", which FalsoJNI never frees.
// Cache the constant ones so that repeated calls don't leak.
#define CONST_BYTES(fn, value) \
    static jobject fn(jmethodID id, va_list args) { \
        static jobject cached; \
        if (!cached) cached = bytes(value); \
        return cached; \
    }

CONST_BYTES(getEmpty, "")
CONST_BYTES(getVersion, "1.1.1")
CONST_BYTES(getPhoneModel, "PSVita")
CONST_BYTES(getMacAddress, "00:00:00:00:00:00")
CONST_BYTES(getZeroId, "0")

static jobject getDataFile(jmethodID id, va_list args) {
    static jstring dir;
    if (!dir) dir = jni->NewStringUTF(&jni, SAVE_PATH);
    return dir;
}

static jobject getFakeObject(jmethodID id, va_list args) { return FAKE_OBJECT; }

static jboolean retTrue(jmethodID id, va_list args)  { return JNI_TRUE; }
static jboolean retFalse(jmethodID id, va_list args) { return JNI_FALSE; }
static jint retZero(jmethodID id, va_list args)      { return 0; }
static jint getCompanyCode(jmethodID id, va_list args) { return COMPANY_CODE; }
static jint getDpi(jmethodID id, va_list args)       { return 220; }
static jint hashCode(jmethodID id, va_list args)     { return APK_SIGNATURE_HASH; }

static void nop(jmethodID id, va_list args) { }

static void playSound(jmethodID id, va_list args) {
    int snd = va_arg(args, int);
    int loop = va_arg(args, int);
    audio_play(snd, loop);
}

static void stopBGM(jmethodID id, va_list args)   { audio_stop_bgm(); }
static void stopSound(jmethodID id, va_list args) { audio_stop_all(); }

static void deleteSaveFile(jmethodID id, va_list args) {
    jstring name = va_arg(args, jstring);
    const char *s = name ? jni->GetStringUTFChars(&jni, name, NULL) : NULL;
    if (!s) return;
    char path[256];
    snprintf(path, sizeof(path), SAVE_PATH "%s", s);
    l_info("deleteSaveFile(%s)", path);
    sceIoRemove(path);
    jni->ReleaseStringUTFChars(&jni, name, (char *)s);
}

static void showAlertDialog(jmethodID id, va_list args) {
    dialogs_request_alert(va_arg(args, int));
}

static void showNetworkMessage(jmethodID id, va_list args) {
    dialogs_request_message("Online features are not available on the Vita.", false);
}

static void showToastNExit(jmethodID id, va_list args) {
    jstring text = va_arg(args, jstring);
    int exit_after = va_arg(args, int);
    const char *s = text ? jni->GetStringUTFChars(&jni, text, NULL) : NULL;
    dialogs_request_message(s ? s : "The game reported an error.", exit_after);
    if (s) jni->ReleaseStringUTFChars(&jni, text, (char *)s);
}

static void OnUIStatusChange(jmethodID id, va_list args) {
    if (va_arg(args, int) == 0x68) dialogs_request_exit();
}

static void updateDialogue(jmethodID id, va_list args) {
    dialogs_request_message("The game library did not accept the APK signature.\n"
                            "Use the original, unmodified 1.1.1 APK.", true);
}

enum {
    M_getMacAddress = 1, M_getAndroidID, M_getApplicationID, M_getInputKeyboardResult,
    M_getOldPhoneNumber, M_getPhoneModel, M_getPhoneNumber, M_getSimSerialNumber,
    M_getVersion, M_getDataFile, M_getPackageManager, M_getPackageName, M_getPackageInfo,
    M_isEnglish, M_isKorean, M_isOfferwallEnabled, M_isPushState, M_isTablet,
    M_getAdVersion, M_getCompanyCode, M_getDpi, M_getGameDifficulty, M_hashCode,
    M_playSound, M_stopBGM, M_stopSound, M_deleteSaveFile, M_showAlertDialog,
    M_showNetworkMessage, M_showToastNExit, M_OnUIStatusChange, M_updateDialogue, M_nop,
};

NameToMethodID nameToMethodId[] = {
    { M_getMacAddress, "getMacAddress", METHOD_TYPE_OBJECT },
    { M_getAndroidID, "getAndroidID", METHOD_TYPE_OBJECT },
    { M_getApplicationID, "getApplicationID", METHOD_TYPE_OBJECT },
    { M_getInputKeyboardResult, "getInputKeyboardResult", METHOD_TYPE_OBJECT },
    { M_getOldPhoneNumber, "getOldPhoneNumber", METHOD_TYPE_OBJECT },
    { M_getPhoneModel, "getPhoneModel", METHOD_TYPE_OBJECT },
    { M_getPhoneNumber, "getPhoneNumber", METHOD_TYPE_OBJECT },
    { M_getSimSerialNumber, "getSimSerialNumber", METHOD_TYPE_OBJECT },
    { M_getVersion, "getVersion", METHOD_TYPE_OBJECT },
    { M_getDataFile, "getDataFile", METHOD_TYPE_OBJECT },
    { M_getPackageManager, "getPackageManager", METHOD_TYPE_OBJECT },
    { M_getPackageName, "getPackageName", METHOD_TYPE_OBJECT },
    { M_getPackageInfo, "getPackageInfo", METHOD_TYPE_OBJECT },
    { M_isEnglish, "isEnglish", METHOD_TYPE_BOOLEAN },
    { M_isKorean, "isKorean", METHOD_TYPE_BOOLEAN },
    { M_isOfferwallEnabled, "isOfferwallEnabled", METHOD_TYPE_BOOLEAN },
    { M_isPushState, "isPushState", METHOD_TYPE_BOOLEAN },
    { M_isTablet, "isTablet", METHOD_TYPE_BOOLEAN },
    { M_getAdVersion, "getAdVersion", METHOD_TYPE_INT },
    { M_getCompanyCode, "getCompanyCode", METHOD_TYPE_INT },
    { M_getDpi, "getDpi", METHOD_TYPE_INT },
    { M_getGameDifficulty, "getGameDifficulty", METHOD_TYPE_INT },
    { M_hashCode, "hashCode", METHOD_TYPE_INT },
    { M_playSound, "playSound", METHOD_TYPE_VOID },
    { M_stopBGM, "stopBGM", METHOD_TYPE_VOID },
    { M_stopSound, "stopSound", METHOD_TYPE_VOID },
    { M_deleteSaveFile, "deleteSaveFile", METHOD_TYPE_VOID },
    { M_showAlertDialog, "showAlertDialog", METHOD_TYPE_VOID },
    { M_showNetworkMessage, "showNetworkMessage", METHOD_TYPE_VOID },
    { M_showToastNExit, "showToastNExit", METHOD_TYPE_VOID },
    { M_OnUIStatusChange, "OnUIStatusChange", METHOD_TYPE_VOID },
    { M_updateDialogue, "updateDialogue", METHOD_TYPE_VOID },
    // Ads, shops, push messages, web pages and the on-screen keyboard
    { M_nop, "hideKeyboard", METHOD_TYPE_VOID },
    { M_nop, "showKeyboard", METHOD_TYPE_VOID },
    { M_nop, "hideLoadingDialog", METHOD_TYPE_VOID },
    { M_nop, "showLoadingDialog", METHOD_TYPE_VOID },
    { M_nop, "openGamevilCPIOfferWall", METHOD_TYPE_VOID },
    { M_nop, "openUrl", METHOD_TYPE_VOID },
    { M_nop, "requestGamevilGift", METHOD_TYPE_VOID },
    { M_nop, "setPushState", METHOD_TYPE_VOID },
    { M_nop, "showAwardGamevilCPIDialog", METHOD_TYPE_VOID },
    { M_nop, "showAwardTapjoyDialog", METHOD_TYPE_VOID },
    { M_nop, "showBuyGoldDialog", METHOD_TYPE_VOID },
    { M_nop, "showDummy", METHOD_TYPE_VOID },
    { M_nop, "showGiftDialog", METHOD_TYPE_VOID },
    { M_nop, "showReconfirmDialog", METHOD_TYPE_VOID },
};

MethodsObject methodsObject[] = {
    { M_getMacAddress, getMacAddress },
    { M_getAndroidID, getZeroId },
    { M_getApplicationID, getEmpty },
    { M_getInputKeyboardResult, getEmpty },
    { M_getOldPhoneNumber, getZeroId },
    { M_getPhoneModel, getPhoneModel },
    { M_getPhoneNumber, getZeroId },
    { M_getSimSerialNumber, getZeroId },
    { M_getVersion, getVersion },
    { M_getDataFile, getDataFile },
    { M_getPackageManager, getFakeObject },
    { M_getPackageName, getFakeObject },
    { M_getPackageInfo, getFakeObject },
};
MethodsBoolean methodsBoolean[] = {
    { M_isEnglish, retTrue },
    { M_isKorean, retFalse },
    { M_isOfferwallEnabled, retFalse },
    { M_isPushState, retFalse },
    { M_isTablet, retFalse },
};
MethodsInt methodsInt[] = {
    { M_getAdVersion, retZero },
    { M_getCompanyCode, getCompanyCode },
    { M_getDpi, getDpi },
    { M_getGameDifficulty, retZero },
    { M_hashCode, hashCode },
};
MethodsVoid methodsVoid[] = {
    { M_playSound, playSound },
    { M_stopBGM, stopBGM },
    { M_stopSound, stopSound },
    { M_deleteSaveFile, deleteSaveFile },
    { M_showAlertDialog, showAlertDialog },
    { M_showNetworkMessage, showNetworkMessage },
    { M_showToastNExit, showToastNExit },
    { M_OnUIStatusChange, OnUIStatusChange },
    { M_updateDialogue, updateDialogue },
    { M_nop, nop },
};
MethodsByte methodsByte[] = {};
MethodsChar methodsChar[] = {};
MethodsDouble methodsDouble[] = {};
MethodsFloat methodsFloat[] = {};
MethodsLong methodsLong[] = {};
MethodsShort methodsShort[] = {};

enum { F_myActivity = 1, F_signatures };

NameToFieldID nameToFieldId[] = {
    { F_myActivity, "myActivity", FIELD_TYPE_OBJECT },
    { F_signatures, "signatures", FIELD_TYPE_OBJECT },
};
FieldsObject fieldsObject[] = {
    { F_myActivity, FAKE_OBJECT },
    { F_signatures, NULL }, // filled in by java_init()
};
FieldsBoolean fieldsBoolean[] = {};
FieldsByte fieldsByte[] = {};
FieldsChar fieldsChar[] = {};
FieldsDouble fieldsDouble[] = {};
FieldsFloat fieldsFloat[] = {};
FieldsInt fieldsInt[] = {};
FieldsLong fieldsLong[] = {};
FieldsShort fieldsShort[] = {};

__FALSOJNI_IMPL_CONTAINER_SIZES

void java_init(void) {
    // PackageInfo.signatures: one Signature object
    setObjectFieldValueById((jfieldID)F_signatures,
                            jni->NewObjectArray(&jni, 1, FAKE_OBJECT, FAKE_OBJECT));
}
