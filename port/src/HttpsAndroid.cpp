/* OpenPlanet Engine - HTTPS download, Android (HttpURLConnection over JNI)
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 * See port/include/PlatformHttps.h. The Java side is OpenPlanetActivity.httpsDownload;
 * it reports progress through nativeDownloadProgress (below). */
#ifdef __ANDROID__
#include <PlatformHttps.h>
#include <SDL3/SDL.h>
#include <jni.h>

static thread_local const PortDownloadProgress *g_pProgress = nullptr;

extern "C" JNIEXPORT jboolean JNICALL
Java_org_openplanet_engine_OpenPlanetActivity_nativeDownloadProgress(JNIEnv *, jclass, jlong nDone, jlong nTotal)
	{
	if (g_pProgress && *g_pProgress && !(*g_pProgress)((uint64_t) nDone, (uint64_t) nTotal)) return JNI_FALSE;
	return JNI_TRUE;
	}

bool PortHttpsGet(const std::string &sUrl, const std::string &sOutFile, uint64_t nMax,
                  std::string &rError, const PortDownloadProgress &fnProgress)
	{
	JNIEnv *env = (JNIEnv *) SDL_GetAndroidJNIEnv(); /* attaches this worker thread */
	jobject activity = (jobject) SDL_GetAndroidActivity();
	if (!env || !activity) { rError = "no Java environment"; return false; }
	/* the class of the activity object: FindClass on a native thread would not see app classes */
	jclass cls = env->GetObjectClass(activity);
	jmethodID m = cls ? env->GetStaticMethodID(cls, "httpsDownload", "(Ljava/lang/String;Ljava/lang/String;J)Ljava/lang/String;") : nullptr;
	if (!m) { if (env->ExceptionCheck()) env->ExceptionClear(); env->DeleteLocalRef(activity); rError = "httpsDownload not found"; return false; }
	jstring jUrl = env->NewStringUTF(sUrl.c_str()), jPath = env->NewStringUTF(sOutFile.c_str());
	g_pProgress = &fnProgress;
	jstring jErr = (jstring) env->CallStaticObjectMethod(cls, m, jUrl, jPath, (jlong) nMax);
	g_pProgress = nullptr;
	bool ok = true;
	if (env->ExceptionCheck()) { env->ExceptionClear(); rError = "download failed (Java exception)"; ok = false; }
	else if (jErr)
		{
		const char *sz = env->GetStringUTFChars(jErr, nullptr);
		rError = sz ? sz : "download failed"; ok = false;
		if (sz) env->ReleaseStringUTFChars(jErr, sz);
		env->DeleteLocalRef(jErr);
		}
	env->DeleteLocalRef(jUrl); env->DeleteLocalRef(jPath); env->DeleteLocalRef(cls); env->DeleteLocalRef(activity);
	return ok;
	}
#endif
