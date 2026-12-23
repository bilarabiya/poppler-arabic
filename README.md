<div align="center" dir="rtl">

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/header-dark.png">
  <img alt="القارئ" width="420" src="images/header-light.png">
</picture>

### ابحث في ملفات PDF العربية وانسخ منها

</div>

<div dir="rtl">

كثير من قارئات PDF على لينكس تقرأ النص بمكتبة [poppler](https://poppler.freedesktop.org)، وهي تعرض العربية جيدا لكنها تتعثر في قراءة نصها: تبحث عن كلمة أمامك فلا تجدها، وتنسخ «خلال» فتلصق «خالل». هذه رقع صغيرة تصلح ذلك، ومعها مثبت يجعلها لقارئك وحده ولا يمس مكتبة النظام.

</div>

<div align="center" dir="rtl">

البحث عن `العربية` في الصفحة نفسها

**قبل**

<img alt="لا نتائج في poppler الأصلية" src="images/before.png">

**بعد**

<img alt="أربع نتائج بعد الإصلاح" src="images/after.png">

</div>

<div dir="rtl">

## ما الذي تغير

1. **البحث يجد الهمزات**: لم تكن أي كلمة فيها أ أو إ أو آ تظهر في النتائج.
2. **البحث يتجاهل التشكيل والتطويل**: تكتب `عليكم` فتجد «عَلَيْكُمْ». وإن كتبت التشكيل طابقه كما هو.
3. **«لا» في مكانها**: `الاسم` بدل `االسم`، سواء خزنها الملف مرتبة أو معكوسة.
4. **الكلمة لا تتقطع**: `المكتبة` بدل `المكت ب ة`.
5. **التشكيل على حرفه**: `بناءً` بدل `بنا ًء`.
6. **النسخ نظيف**: لا علامات خفية حول الكلمات، والإنجليزية وسط السطر العربي مرتبة.
7. **أول الصفحة وآخرها**: لا يتخطى البحث السطر الأعلى، ولا يسقط التحديد السطر الأخير.

شكل الصفحات لا يتغير، ولا نص الملفات الإنجليزية.

## التثبيت

يعمل مع الإصدار 26.12.0 من poppler وحده، وهو إصدار آرتش اليوم. يتحقق المثبت من ذلك ويتوقف إن اختلف.

</div>

```sh
sudo pacman -S --needed base-devel cmake git
git clone https://github.com/bilarabiya/poppler-arabic
cd poppler-arabic
./install.sh
```

<div dir="rtl">

ينزل المثبت شفرة poppler من موقعها ويبنيها، ثم يضع المكتبة في <code dir="ltr">&#126;/.local/lib/poppler-arabic</code> ومشغلا صغيرا في <code dir="ltr">&#126;/.local/bin</code>، دون كلمة سر المدير. وهو مجهز لقارئ [zathura](https://pwmt.org/projects/zathura/)، ولغيره اكتب اسمه: <code dir="ltr">./install.sh evince</code>

لإزالة كل شيء: <code dir="ltr">./install.sh undo</code>

## حدود معروفة

1. إذا حدث نظامك poppler إلى إصدار أحدث عاد القارئ إلى مكتبة النظام دون تنبيه.
2. جرب مع zathura. أما غيره فلم يجرب بعد.
3. لا يصلح خطأ في الملف نفسه، كملف يخزن جزءا من الحرف على أنه مسافة، ولا نص الكتب المصورة.
4. البحث يفرق بين أ و ا، وبين ة و ه.
5. قد تنسخ السنوات <code dir="ltr">2018-2019</code> معكوسة.

## للمطورين

الرقع في `patches` وتطبق بالترتيب. تحتاج الاختبارات إلى python-gobject:

</div>

```sh
LD_LIBRARY_PATH=~/.local/lib/poppler-arabic python3 tests/test.py
```

<br>

<div align="center" dir="rtl">

جزء من [بالعربية](https://github.com/bilarabiya) · رخصة GPL 2

</div>
