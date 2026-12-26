# R8 rules for the release build (minifyEnabled true in build.gradle).
# SDL's Java side is called from native code by name (JNI), and the manifest names the activity class.
-keep class org.libsdl.app.** { *; }
-keep class org.phoenixd123.sh3pc.** { *; }
-keepclasseswithmembernames,includedescriptorclasses class * {
    native <methods>;
}
