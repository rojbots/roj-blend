# سجل التغييرات والقرارات الهندسية (CHANGELOG)

## v1.0.0 — الإصدار الأول الكامل (2026-11-30)
- **قرار معماري #1 (الاستقلالية عن ثنائي Blender المكتبي):** بناء نواة C++17 أصلية (`libblendcraft.so`) مع محلل SDNA مستقل + محرك PBR للهواتف بدلاً من تغليف Blender المكتبي الثقيل، لضمان حجم صغير (4.3 MB) وتشغيل سلس على الهواتف المتوسطة.
- **قرار معماري #2 (دعم Zstandard مدمج):** تضمين مصادر `zstd 1.5.6` (فك الضغط فقط مع `ZSTD_DISABLE_ASM=1`) مباشرة في CMake لدعم ملفات Blender 3.0+ المضغوطة متعددة الإطارات دون اعتماديات خارجية.
- **المرحلة 1:** إعداد مشروع Android (`app.blendcraft.studio`) بـ Gradle 8.7 وAndroid NDK r26d وJetpack Compose ومكتبة الرياضيات `Math3D.h`.
- **المرحلة 2:** بناء `BlendDecompressor`, `SdnaSchema`, `BlendFile`, `BlendSceneLoader`, `LodGenerator` واختبارها ضد 5 ملفات `.blend` حقيقية مولّدة بـ Blender 3.4.1 (نجاح 5/5).
- **المرحلة 3:** بناء `SceneManager`, `AnimationSystem`, `AdaptiveQualityController`, `VulkanProbe`, `RenderEngine` (GLES 3.0 PBR + GPU Skinning + PCF Shadows + Dynamic Resolution FBO)، وطبقة Kotlin/Compose (`ViewportTouchController`, `HomeLibraryScreen`, `ViewportScreen`, `SettingsScreen`).
- **المرحلة 4:** اجتياز اختبارات التكامل للمشاهد المتعددة والتحريك والجودة التكيفية، إصلاح اسم أيقونة Compose (`RotateRight`)، وإنتاج `app-debug.apk` و`app-release.apk` بنجاح.
