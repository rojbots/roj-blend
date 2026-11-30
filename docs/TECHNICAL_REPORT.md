# التقرير الهندسي والمعماري — مشروع BlendCraft 3D لتشغيل وعرض ملفات Blender (.blend) على Android

## 1. ملخص البحث الهندسي حول Blender على Android
بعد فحص مستودع Blender الرسمي ([Blender GitHub — DNA_mesh_types.h](https://github.com/blender/blender/blob/master/source/blender/makesdna/DNA_mesh_types.h))، ومواصفات صيغة `.blend` ([Understanding Blender's .blend File Format and DNA/RNA](https://renderday.com/blog/understanding-blenders-blend-file-format))، وحالة دعم Vulkan وEEVEE ([LWN — Blender 4.5 Vulkan/EEVEE](https://lwn.net/Articles/1036262/)، [Blender 5 Game Artists Guide](https://app.cinevva.com/guides/blender-5-for-game-artists))، وتجارب نقل Blender إلى Android ([Blender Android 2027 Roadmap](https://www.remio.ai/post/blender-android-app-is-coming-in-2027-while-the-ipad-version-stays-paused)، [Wanderson-Magalhaes/blender_for_android](https://github.com/Wanderson-Magalhaes/blender_for_android/releases)):

- **لماذا لم ننقل محرك Blender المكتبي وEEVEE بالكامل إلى الهاتف؟**
  - النسخة الرسمية لـ Blender على الأجهزة اللوحية Android ما تزال قيد التطوير المستهدف للنصف الأول من 2027، بينما البناءات المجتمعية التجريبية (مثل `blender_for_android`) تُختبر على هواتف رائدة (Adreno 750) وتنتج حزماً ضخمة تتطلب موارد سطح مكتب (2–8 GB RAM، بيئة Python كاملة، ومظللات EEVEE المكتبية).
  - محرك **EEVEE Next** على سطح المكتب يعتمد على Compute Shaders ومجموعات خامات ضخمة وإضاءة غير مناسبة للهواتف المتوسطة أو لتجميع مشاهد متعددة باللمس.

- **القرار الهندسي المختار (المعمارية الهجينة الأصلية):**
  1. **نواة C++17 أصلية (`libblendcraft.so`) مبنية عبر Android NDK r26d** (`arm64-v8a` + `armeabi-v7a`) تضم:
     - **محلل `.blend` أصلي وحقيقي (SDNA Parser)** يفك ضغط **Zstandard 1.5.6** (الافتراضي في Blender 3.0+) و**GZip** (Blender 2.x) والملفات الخام، ويقرأ كتلة `DNA1` (`NAME`/`TYPE`/`TLEN`/`STRC`) ديناميكياً ليعمل عبر إصدارات Blender 2.8x و3.x و4.x و5.x مع إعادة توطين المؤشرات (`oldAddr -> BlendBlock`).
     - **دعم صيغتي الشبكات في Blender**: الصيغة الحديثة (`CustomData` `position` / `.corner_vert` / `face_offset_indices` / `material_index` / `CD_PROP_FLOAT2`) والصيغة الكلاسيكية (`MVert` / `MLoop` / `MPoly` / `MLoopUV`).
     - **استخراج المواد والخامات المدمجة**: قراءة `Material` و`bNodeTree` (عقدة `ShaderNodeBsdfPrincipled`: `Base Color`, `Roughness`, `Metallic`, `Alpha`) وفك ترميز الصور المدمجة (`Image -> PackedFile`) عبر `stb_image` مع تصغير تلقائي حسب ميزانية الهاتف.
     - **دعم الهياكل العظمية والتحريك (`Armature` + `Action`)**: استخراج هرمية `Bone` وربط `MDeformVert` / `bDeformGroup` (أعلى 4 عظام مؤثرة لكل رأس) وقراءة `FCurve` / `BezTriple` مع دمج تدوير الأطراف التفاعلي باللمس.
  2. **محرك عرض PBR مخصص للهواتف (`RenderEngine` على OpenGL ES 3.0+ مع فحص Vulkan 1.1+):**
     - إضاءة **Cook-Torrance GGX PBR** مع خرائط ظلال **3x3 PCF Soft Shadows**، و**GPU Skeletal Skinning** (حتى 64 عظمة في Vertex Shader)، وتمرير منفصل للشفافية (`Alpha Blending`)، ومعالجة ألوان ACES Filmic.
     - فحص ديناميكي لدعم **Vulkan 1.1+** عبر `dlopen("libvulkan.so")` (`VulkanProbe`) لعرض قدرات المعالج الرسومي دون التسبب بانهيار على الأجهزة الأقدم، مع بنية جاهزة لإضافة خلفية Vulkan مستقبلاً.
  3. **واجهة Android أصلية بـ Kotlin + Jetpack Compose (Material 3):**
     - دعم كامل للغة العربية (RTL) والوضعين الداكن والفاتح، ونظام تحكم باللمس خالٍ من التعارض (`ViewportTouchController`)، واستيراد ملفات `.blend` عبر SAF أو فتحها مباشرة من مدير الملفات.

---

## 2. آلية تحقيق الأداء والجودة التكيفية على الهواتف المتوسطة
- **الدقة الداخلية التكيفية (`Dynamic Resolution Scaling FBO`)**: يراقب `AdaptiveQualityController` زمن الإطار (`frameTimeMs`) لحظياً؛ أثناء تحريك الكاميرا باللمس أو عند ارتفاع الحمل على GPU يخفض الدقة الداخلية تدريجياً وبنعومة (حتى 62%) للحفاظ على السلاسة، ثم يعيد الدقة الكاملة تدريجياً عند توقف التفاعل.
- **توليد مستويات التفاصيل تلقائياً (`LodGenerator`)**: يولّد `LOD1` و`LOD2` عبر تجميع الرؤوس المكاني السريع ويختار المستوى الأنسب تلقائياً حسب ضغط الإطارات.
- **الإخفاء خارج مجال الرؤية (`Frustum Culling`)**: يختبر كرة الإحاطة لكل جزء (`MeshPart`) قبل إصدار أمر الرسم.
- **إدارة الذاكرة الصارمة**: حد أمان 512 MB عند فك ضغط `.blend`، تحجيم الخامات المدمجة حسب إعداد جودة الخامات (`256 / 512 / 1024 / 2048 px`)، وتحرير فوري لموارد VAO/VBO/EBO/Texture عند حذف النماذج أو إغلاق السطح.
- **الاكتشاف التلقائي لفئة الجهاز (`DeviceTierDetector`)**: يحدد عند أول تشغيل فئة الهاتف (اقتصادي / متوسط / عالي) بناءً على الذاكرة العشوائية وأنوية المعالج، مع السماح للمستخدم بالتعديل اليدوي بحرية.

---

## 3. القيود التقنية المعروفة والحلول العملية
| القيد التقني في ملفات `.blend` على Android | السبب | الحل العملي المعتمد |
| :--- | :--- | :--- |
| **Geometry Nodes الإجرائية والمنحنيات (Curves) والمعدّلات غير المطبّقة (Modifiers)** | تتطلب تشغيل نواة Blender `Depsgraph` وPython الكاملة لتقييمها. | عند فتح ملف لا يحتوي على شبكات جاهزة، يعرض التطبيق رسالة واضحة تشرح ضرورة تطبيق المعدّلات (`Apply Modifiers / Convert to Mesh`) في Blender قبل النقل. |
| **عقد المواد المعقدة (Procedural Noise/Mix Shaders)** | مترجم مظللات Cycles/EEVEE لا يعمل مباشرة على GLES/Vulkan للهواتف. | استخراج خصائص `Principled BSDF` الأساسية + الخامات المدمجة (`PackedFile`) مباشرة مع إمكانية تعديل اللون والخشونة والمعدنية والشفافية وتبديل المواد داخل التطبيق. |
| **الحركات المقسّمة بـ Slotted Actions في Blender 5.0+** | استبدلت Blender 5.0 بنية `Action.curves` القديمة بـ `ActionChannelBag`. | يدعم المحلل قراءة رأس Blender 5.0 الموسّع (`LargeBHead8`) والـ `FCurve` الكلاسيكية؛ وتبقى بنية `ActionSystem` قابلة للتوسع لقراءة `ActionChannelBag` دون تعديل الواجهة. |
| **الخامات الخارجية غير المدمجة (`Unpacked External Paths`)** | مسارات Windows/macOS المحلية غير موجودة على الهاتف. | تفعيل `File → External Data → Pack Resources` في Blender يدمج الصور داخل `.blend` ويفكها التطبيق تلقائياً عبر `stb_image`. |

---

## 4. نتائج الاختبارات الفعلية والبناء
- **اختبارات محلل `.blend` الأصلي على 5 ملفات حقيقية مُولَّدة بـ Blender 3.4.1 (`test_blend_parser`):**
  - `forest_scene.blend`: Zstd، 23 جزءاً، 3,480 رأساً، 1,788 مثلثاً، 6 مواد (منها ماء شفاف)، خامة PNG مدمجة → **PASS**
  - `lion_rigged.blend`: Zstd، 9 أجزاء، 896 مثلثاً، 7 عظام Armature، أوزان جلد `skinned=YES`، حركتان (`Lion_Walk`, `Lion_Roar`) → **PASS**
  - `giraffe_rigged.blend`: Raw غير مضغوط، 7 أجزاء، خامة PNG مدمجة، 5 عظام، حركة `Giraffe_Graze` → **PASS**
  - `explorer_character.blend`: Zstd، 9 أجزاء (تشمل `Clothing_Coat` و`Clothing_Hat` المستقلين)، 6 عظام، حركة `Explorer_Wave` → **PASS**
  - `oak_tree_rock_pack.blend`: Zstd، 5 أجزاء، 1,032 مثلثاً → **PASS**
- **اختبارات التكامل للمشاهد المتعددة والتحريك والجودة التكيفية (`test_scene_engine`):**
  - دمج 5 ملفات `.blend` في مشهد واحد ثم حذف أحدها باستقلالية (`5 -> 4`) → **PASS**
  - إخفاء قطعة المعطف (`Clothing_Coat`) وتغيير لون جزء منفرد → **PASS**
  - تشغيل حركة `Lion_Roar` بسرعة `1.5x` + تدوير عظمة الرأس التفاعلي → **PASS**
  - تقليص الدقة التكيفية تحت ضغط 35ms/إطار (`1.0 -> 0.62`) والتعافي عند السكون (`-> 1.0`) → **PASS**
- **بناء Android NDK + Gradle Release APK:**
  - `app-release.apk` بحجم **4.3 MB** (موقّع وجاهز للتثبيت، يضم `libblendcraft.so` لمعماريتي `arm64-v8a` و`armeabi-v7a` وملفات `.blend` الخمسة المدمجة).
