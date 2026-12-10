# نظام بناء MXPF باستخدام CMake

يشرح هذا المستند كيف يهيّئ المشروع ويبني المكتبة على المنصات المختلفة باستخدام `CMakeLists.txt` و`CMakePresets.json`.

## المتطلبات

- CMake 3.21 أو أحدث.
- مترجم C وC++ يدعمه CMake؛ يستخدم المشروع معيار C++17.
- Ninja عند استخدام إعدادات Unix الافتراضية.
- أدوات المنصة المستهدفة عند البناء المتقاطع:
  - Android: Android NDK ومتغير البيئة `ANDROID_NDK_HOME`.
  - WebAssembly: Emscripten SDK ومتغير البيئة `EMSDK`.
  - iOS/macOS: Xcode وأدوات Apple.
  - Windows: Visual Studio 2022 لمسبار `windows-x64`.

اعرض الإعدادات المتاحة بالأمر:

```sh
cmake --list-presets
```

## ماذا يفعل `CMakeLists.txt`؟

1. **تهيئة المشروع:** يعرّف المشروع باسم `MXPF` وإصدار `0.1.0`، ويدعم C وC++. على Apple يفعّل أيضًا Objective-C وObjective-C++.
2. **تحديد المنصة:** يختار قيمة داخلية حسب نظام الهدف:

   | النظام | قيمة المنصة |
   | --- | --- |
   | Emscripten | `website` |
   | Android | `android` |
   | Apple | `darwin` |
   | Windows | `windows` |
   | Unix/Linux | `unixlike` |

   تُستخدم القيمة لاختيار مصادر المنصة من `src/<platform>/`، إلى جانب المصادر المشتركة في `src/core/`.
3. **خيارات البناء:** يوفّر `MXPF_BUILD_STATIC` و`MXPF_BUILD_SHARED` لبناء المكتبة الثابتة أو المشتركة، و`MXPF_BUILD_TESTS` للاختبارات، و`MXPF_BUILD_EXAMPLES` للأمثلة. يجب تفعيل نوع واحد من المكتبات على الأقل. الاختبارات مفعّلة افتراضيًا عندما يكون MXPF هو المشروع الرئيسي، والأمثلة معطّلة افتراضيًا.
4. **إعداد المترجم:** يفرض C++17، ويعطّل امتدادات المعيار، ويفعّل PIC. تُستخدم تحذيرات `/W4` مع MSVC و`-Wall -Wextra -Wpedantic` مع المترجمات الأخرى.
5. **إعداد الأهداف:** ينشئ الهدفين `MXPF_static` و`MXPF_shared` وفق الخيارات. تتوفر الأسماء المستعارة `MXPF::static` و`MXPF::shared`، أما `MXPF::MXPF` فيشير إلى الثابتة إذا كانت مفعّلة، وإلا إلى المشتركة.
6. **الاختبارات والأمثلة:** يضيف مجلدي `tests/` و`examples/` فقط إذا كان الخيار المعني مفعّلًا وكان المجلد يحتوي على `CMakeLists.txt`.
7. **التثبيت:** يضيف قواعد تثبيت الأهداف وملفات `include/` عندما يُبنى المشروع كمشروع رئيسي.

إذا لم يعثر CMake على ملفات مصدر، ينشئ الملف مصدرًا مؤقتًا فارغًا ويطبع تحذيرًا. يسمح ذلك بإكمال الإعداد، لكنه لا ينتج مكتبة وظيفية.

## إعدادات `CMakePresets.json`

تحدد الإعدادات أسماء المولدات ومجلدات البناء وخيارات CMake:

- `base` إعداد مخفي مشترك يستخدم `Ninja Multi-Config`، ويضع الناتج في `build/<اسم-الإعداد>`. يفعّل الاختبارات ويعطّل الأمثلة.
- `cross-base` يرث من `base` ويعطّل الاختبارات؛ ترث منه إعدادات iOS وAndroid وWebAssembly.
- `windows-x64` يستخدم Visual Studio 2022 بمعمارية x64.
- `unix` مخصص لـ Linux وBSD.
- `darwin-macos` يبني إصدار macOS شاملًا لـ `arm64` و`x86_64`، مع حد أدنى للنظام `12.0`.
- `darwin-ios` يستخدم Xcode و`arm64`، مع حد أدنى لـ iOS هو `15.0`.
- إعدادات Android الثلاثة تستهدف `arm64-v8a` أو `armeabi-v7a` أو `x86_64`، وتستخدم Android API 24 و`c++_shared`.
- `web-wasm` يستخدم ملف أدوات Emscripten.
- إعدادات البناء تختار `Debug` أو `Release` لإعداد التهيئة المناسب. إعدادات الاختبار معرّفة لـ Windows وUnix وmacOS.

المسبارات المقيّدة بنظام مضيف (مثل Windows وmacOS وUnix) تظهر فقط على الأنظمة المطابقة لشرطها. قد يتطلب إعداد Android أو Web متغير البيئة المشار إليه أعلاه حتى يمكن العثور على ملف الأدوات.

## البناء باستخدام الإعدادات المسبقة

أمثلة للأوامر على الأنظمة المناسبة:

```sh
# Linux أو BSD
cmake --preset unix
cmake --build --preset unix-debug
ctest --preset unix-test

# Windows
cmake --preset windows-x64
cmake --build --preset windows-x64-debug
ctest --preset windows-x64-test

# macOS
cmake --preset darwin-macos
cmake --build --preset darwin-macos-debug
ctest --preset darwin-macos-test
```

للبناء بوضع Release، استخدم اسم إعداد البناء المنتهي بـ `release` بدلًا من `debug`. تُظهر إعدادات الاختبار نتائج الاختبارات الفاشلة. يتجاهل `noTestsAction: ignore` حالة عدم وجود اختبارات مسجلة بدلًا من اعتبارها خطأ.

مثال للبناء المتقاطع:

```sh
cmake --preset android-arm64
cmake --build --preset android-arm64-release
```

يمكن كذلك تمرير خيارات إضافية عند التهيئة، مثل تعطيل المكتبة المشتركة:

```sh
cmake --preset unix -DMXPF_BUILD_SHARED=OFF
```

## البناء دون Presets

يمكن تهيئة المشروع يدويًا باستخدام مولّد CMake متاح على جهازك:

```sh
cmake -S . -B build
cmake --build build
```

للبناء بوضع Release مع مولّد متعدد الإعدادات:

```sh
cmake --build build --config Release
```

## ملاحظات مهمّة

- يختار CMake مصادر Unix باسم المجلد `src/unixlike/`، لكن شرط إضافة مكتبات المنصة في `CMakeLists.txt` يفحص القيمة `unix`. بينما قيمة المنصة في هذا المشروع هي `unixlike`؛ لذلك لن يضيف الشرط الحالي `Threads::Threads` و`${CMAKE_DL_LIBS}` على Unix/Linux. ينبغي تصحيح الشرط إلى `unixlike` إذا كانت هذه المكتبات مطلوبة.
- إعدادا `base` و`cross-base` يختاران `Ninja Multi-Config`، لكن Windows وiOS يستبدلان المولد بـ Visual Studio وXcode على التوالي.
- إذا أُدرج المشروع داخل مشروع آخر، لا تُنفّذ قواعد التثبيت الموجودة في القسم الأخير؛ فهي مشروطة بأن يكون MXPF المشروع الرئيسي.
