<div align="center" dir="rtl">

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/header-dark.png">
  <img alt="القارئ" width="420" src="images/header-light.png">
</picture>

### ابحث في ملفات PDF العربية وانسخ منها

<p align="center" dir="rtl">
<a href="https://github.com/bilarabiya/poppler-arabic/releases/latest"><picture><source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/bilarabiya/.github/main/badges/poppler-arabic/version-dark.svg"><img alt="الإصدار" src="https://raw.githubusercontent.com/bilarabiya/.github/main/badges/poppler-arabic/version-light.svg"></picture></a>
<a href="https://github.com/bilarabiya/poppler-arabic/actions/workflows/test.yml"><picture><source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/bilarabiya/.github/main/badges/poppler-arabic/tests-dark.svg"><img alt="الاختبارات" src="https://raw.githubusercontent.com/bilarabiya/.github/main/badges/poppler-arabic/tests-light.svg"></picture></a>
<a href="https://github.com/bilarabiya/poppler-arabic/blob/main/LICENSE"><picture><source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/bilarabiya/.github/main/badges/poppler-arabic/license-dark.svg"><img alt="الرخصة" src="https://raw.githubusercontent.com/bilarabiya/.github/main/badges/poppler-arabic/license-light.svg"></picture></a>
<a href="https://bilarabiya.github.io/projects/poppler-arabic/"><picture><source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/bilarabiya/.github/main/badges/poppler-arabic/page-dark.svg"><img alt="الشرح في الموقع" src="https://raw.githubusercontent.com/bilarabiya/.github/main/badges/poppler-arabic/page-light.svg"></picture></a>
</p>

</div>

<div dir="rtl">

كثير من قارئات PDF على لينكس تقرأ النص بمكتبة [poppler](https://poppler.freedesktop.org)، وهي تعرض العربية جيدا لكنها تتعثر في قراءة نصها: تبحث عن كلمة أمامك فلا تجدها، وتنسخ «خلال» فتلصق «خالل». هذه رقع صغيرة تصلح ذلك، ومعها مثبّت يجعلها لقارئك وحده ولا يمس مكتبة النظام.

</div>

<div align="center" dir="rtl">

البحث عن `العربية` في صفحة PDF

<p align="center"><img alt="البحث عن العربية في صفحة PDF يلوّن الكلمة في أربعة مواضع" src="images/demo.gif"></p>

</div>

<div dir="rtl">

## ما الذي تغير

1. **البحث يجد الهمزات**: لم تكن أي كلمة فيها أ أو إ أو آ تظهر في النتائج.
2. **البحث يتجاهل التشكيل والتطويل**: تكتب `عليكم` فتجد «عَلَيْكُمْ»، وتكتب «عَلَيْكُمْ» فتجد `عليكم`.
3. **البحث متسامح**: تكتب `احمد` فتجد «أحمد»، و `رساله` فتجد «رسالة»، و `الي` فتجد «إلى»، و `٢٠٢٦` فتجد «2026».
4. **«لا» في مكانها**: `الاسم` بدل `االسم`، سواء خزّنها الملف مرتّبة أو معكوسة.
5. **الكلمة لا تتقطع**: `المكتبة` بدل `المكت ب ة`.
6. **التشكيل على حرفه**: `بناءً` بدل `بنا ًء`.
7. **النسخ نظيف**: لا علامات خفية حول الكلمات، والإنجليزية وسط السطر العربي مرتّبة.
8. **الصفحة كاملة**: لا يتخطى البحث السطر الأعلى، ولا يضيع سطر حين تحدد الصفحة كلها.

شكل الصفحات لا يتغير، ولا نص الملفات الإنجليزية.

## التثبيت

المكتبة جاهزة، حجم تنزيلها نحو 2.3 م.ب، ولا تحتاج إلى بناء ولا إلى كلمة سر المدير. تعمل على أجهزة <code dir="ltr">x86_64</code>، وجُرّبت على آرتش وفيدورا ودبيان 13 وأوبنتو 24.04.

</div>

```sh
git clone https://github.com/bilarabiya/poppler-arabic
cd poppler-arabic
./install.sh
```

<div dir="rtl">

يضع المثبّت المكتبة في <code dir="ltr">&#126;/.local/lib/poppler-arabic</code> ومشغّلا صغيرا في <code dir="ltr">&#126;/.local/bin</code>، ولا يمس مكتبة النظام. وهو مجهز لقارئ [zathura](https://pwmt.org/projects/zathura/)، ولغيره اكتب اسمه: <code dir="ltr">./install.sh papers</code> لقارئ غنوم، أو <code dir="ltr">./install.sh okular</code> لقارئ كدي.

تحديث poppler في نظامك لا يوقف الإصلاح، فالمكتبة تحمل poppler كاملا داخلها. ويتأكد المشغّل كل مرة أنها ما زالت توافق القارئ، فإن لم توافقه فتحه بمكتبة النظام ونبهك.

لإزالة كل شيء: <code dir="ltr">./install.sh undo</code>

### Okular

يرتب Okular حروف كل سطر من اليسار إلى اليمين بنفسه، فلا تكفيه مكتبة مصلحة. لذلك يحمل المشغّل معه جزءا صغيرا يسأل مكتبتنا عن نص الصفحات العربية، ويترك غيرها كما هي. لا يتغير شيء من ملفات Okular، لكن الجزء يعدّل عمله في الذاكرة وهو يعمل. لذلك لا يعمل إلا مع النسخ التي جربناها، من 25.04 إلى 26.12، ويفتح المشغّل ما بعدها كما هو وينبهك.

## حدود معروفة

1. القارئ يستعمل poppler 26.12.0 الذي في المكتبة، فلا تصله إصلاحات poppler الأمنية من نظامك، بل بنسخة جديدة من هنا.
2. جُرّب مع zathura و Papers و Okular. أما غيرها فلم يُجرَّب بعد.
3. لا يصلح خطأ في الملف نفسه، كملف يخزن جزءا من الحرف على أنه مسافة، ولا نص الكتب المصورة.
4. ثمن التسامح أن البحث عن «علي» يجد «على» أيضا. ولمن يريد الحرف بعينه خيار مطابقة حالة الأحرف في Papers و Okular، أما zathura فليس فيه هذا الخيار.
5. قد تنسخ السنوات <code dir="ltr">2018-2019</code> معكوسة.

## للمطورين

الرقع في `patches` وتُطبَّق بالترتيب. ويُبنى جزء Okular على دبيان 13 نظيف، ثم المكتبة على أوبنتو 24.04 نظيف:

</div>

```sh
mkdir -p out
docker run --rm -v "$PWD:/src:ro" -v "$PWD/out:/out" debian:13 sh /src/release/okular.sh
docker run --rm -v "$PWD:/src:ro" -v "$PWD/out:/out" ubuntu:24.04 sh /src/release/build.sh
```

<div dir="rtl">

وتحتاج الاختبارات إلى python-gobject:

</div>

```sh
LD_LIBRARY_PATH=~/.local/lib/poppler-arabic python3 tests/test.py
```

<br>

<div align="center" dir="rtl">

جزء من [بالعربية](https://github.com/bilarabiya) · رخصة GPL 2

</div>
