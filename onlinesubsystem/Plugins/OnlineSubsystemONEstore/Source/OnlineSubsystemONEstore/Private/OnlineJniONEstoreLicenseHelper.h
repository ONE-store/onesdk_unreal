// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"

#if USE_ANDROID_JNI
#include "Android/AndroidJavaEnv.h"

namespace UE::Jni
{
	/**
	 * Typed JNI binding for com.epicgames.unreal.ONEstoreLicenseHelper (App License Checker).
	 *
	 * The Java class is only part of the APK when bEnableAppLicenseCheck was set at package time, hence
	 * bIsOptional: the engine boots without it and FONEstoreJavaBridge::InitLicense() reports the absence.
	 * Same conventions as FONEstoreStoreHelper. Keep in sync with ONEstoreLicenseHelper.java.
	 */
	struct FONEstoreLicenseHelper : Java::Lang::FObject
	{
		static constexpr bool bIsOptional = true;
		static constexpr FAnsiStringView ClassName = "com/epicgames/unreal/ONEstoreLicenseHelper";

		// --------------------------------------------------------------- C++ -> Java (static methods)
		inline static TMember<FONEstoreLicenseHelper, void (jstring)>        initialize;
		inline static TMember<FONEstoreLicenseHelper, void (jint, jboolean)> queryLicense;
		inline static TMember<FONEstoreLicenseHelper, void ()>               destroy;

		static constexpr FMember Members[]
		{
			UE_JNI_MEMBER(initialize),
			UE_JNI_MEMBER(queryLicense),
			UE_JNI_MEMBER(destroy)
		};

		// --------------------------------------------------------------- Java -> C++ (static natives)
		/** Status: 1 granted, 2 denied, 3 error (ONEstoreLicenseHelper.STATUS_*). */
		static void JNICALL nativeLicenseResult(JNIEnv* Env, jclass Clazz, jint RequestId, jint Status, jint ErrorCode,
			jstring License, jstring Signature, jstring Message, jstring PackageName);

		static constexpr FNativeMethod NativeMethods[]
		{
			UE_JNI_NATIVE_METHOD(nativeLicenseResult)
		};
	};

	template struct TInitialize<FONEstoreLicenseHelper>;
}
#endif // USE_ANDROID_JNI
