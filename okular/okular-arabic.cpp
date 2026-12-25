#include <QByteArray>
#include <QHash>
#include <QMutex>
#include <QString>
#include <QUrl>
#include <core/area.h>
#include <core/page.h>
#include <core/textpage.h>
#include <cstring>
#include <dlfcn.h>
#include <link.h>
#include <algorithm>
#include <memory>
#include <poppler-qt6.h>
#include <string>
#include <sys/mman.h>
#include <unistd.h>
#include <utility>

namespace Okular
{
class TextSelection
{
public:
    NormalizedPoint start() const;
    NormalizedPoint end() const;
};
}

namespace
{
const char FIND[] = "_ZNK6Okular4Page8findTextEiRK7QStringNS_15SearchDirectionEN2Qt15CaseSensitivityEPKNS_15RegularAreaRectE";

struct Rectangle {
    double x1, y1, x2, y2;
};

struct Search {
    const char *symbol;
    void *found;
};

int look(dl_phdr_info *info, size_t, void *data)
{
    Search *search = static_cast<Search *>(data);
    if (!strstr(info->dlpi_name, "/libpoppler-qt6.so") && !strstr(info->dlpi_name, "/libOkular6Core.so")) {
        return 0;
    }
    if (void *library = dlopen(info->dlpi_name, RTLD_LAZY | RTLD_NOLOAD)) {
        search->found = dlsym(library, search->symbol);
        dlclose(library);
    }
    return search->found != nullptr;
}

int show(dl_phdr_info *info, size_t, void *data)
{
    if (!strstr(info->dlpi_name, "/libOkular6Core.so")) {
        return 0;
    }
    *static_cast<bool *>(data) = dlopen(info->dlpi_name, RTLD_LAZY | RTLD_NOLOAD | RTLD_GLOBAL) != nullptr;
    return 1;
}

template<typename T> T real(const char *name)
{
    void *found = dlsym(RTLD_NEXT, name);
    if (!found) {
        Search search { name, nullptr };
        dl_iterate_phdr(look, &search);
        found = search.found;
    }
    return reinterpret_cast<T>(found);
}

struct Reader {
    void *(*open)(const char *, const char *, void **) = nullptr;
    void *(*page)(void *, int) = nullptr;
    void (*size)(void *, double *, double *) = nullptr;
    char *(*text)(void *) = nullptr;
    int (*layout)(void *, Rectangle **, unsigned *) = nullptr;
    void (*release)(void *) = nullptr;
    void (*unref)(void *) = nullptr;
    void (*error)(void *) = nullptr;
    bool ready = false;

    Reader()
    {
        Dl_info here;
        if (!dladdr(reinterpret_cast<void *>(look), &here)) {
            return;
        }
        std::string path = here.dli_fname;
        path.replace(path.rfind('/') + 1, std::string::npos, "libpoppler-glib.so.8");
        void *library = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
        if (!library) {
            return;
        }
        const auto find = [&](auto &target, const char *name) {
            target = reinterpret_cast<std::decay_t<decltype(target)>>(dlsym(library, name));
            return target != nullptr;
        };
        ready = find(open, "poppler_document_new_from_file") && find(page, "poppler_document_get_page") && find(size, "poppler_page_get_size") && find(text, "poppler_page_get_text") && find(layout, "poppler_page_get_text_layout")
            && find(release, "g_free") && find(unref, "g_object_unref") && find(error, "g_error_free");
    }
};

Reader &reader()
{
    static Reader one;
    return one;
}

struct Source {
    QString path;
    QByteArray password;
    void *document = nullptr;

    ~Source()
    {
        if (document) {
            reader().unref(document);
        }
    }
};

QMutex lock;
QHash<const void *, std::shared_ptr<Source>> documents;
QHash<const void *, std::pair<std::shared_ptr<Source>, int>> pages;
QHash<const void *, Okular::TextEntity::List> ready;
thread_local std::unique_ptr<Okular::TextEntity::List> pending;
struct Folded {
    QString letters;
    QList<qsizetype> places;
    bool ready = false;
};

struct Found {
    qsizetype begin, end;
};

struct Text {
    Folded folded[3];
    QHash<int, Found> found;
};

QHash<const void *, std::shared_ptr<Text>> ours;
thread_local bool fresh = false;

bool arabic(const QString &text)
{
    for (const QChar c : text) {
        if (c.direction() == QChar::DirR || c.direction() == QChar::DirAL) {
            return true;
        }
    }
    return false;
}

Okular::TextEntity::List read(const std::shared_ptr<Source> &source, int number)
{
    Okular::TextEntity::List list;
    Reader &from = reader();
    if (!source->document) {
        void *problem = nullptr;
        const QByteArray place = QUrl::fromLocalFile(source->path).toEncoded();
        source->document = from.open(place.constData(), source->password.isEmpty() ? nullptr : source->password.constData(), &problem);
        if (problem) {
            from.error(problem);
        }
    }
    void *page = source->document ? from.page(source->document, number) : nullptr;
    if (!page) {
        return list;
    }
    double width = 0, height = 0;
    from.size(page, &width, &height);
    char *raw = from.text(page);
    Rectangle *places = nullptr;
    unsigned count = 0;
    from.layout(page, &places, &count);
    const auto letters = QString::fromUtf8(raw).toUcs4();
    if (width > 0 && height > 0 && letters.size() == count) {
        list.reserve(count);
        for (unsigned i = 0; i < count; i++) {
            if (letters.at(i) == U'\n') {
                if (!list.isEmpty()) {
                    list.last() = Okular::TextEntity(list.last().text() + QLatin1Char('\n'), list.last().area());
                }
                continue;
            }
            const char32_t letter = letters.at(i);
            const Rectangle &r = places[i];
            list.append(Okular::TextEntity(QString::fromUcs4(&letter, 1), Okular::NormalizedRect(qMin(r.x1, r.x2) / width, qMin(r.y1, r.y2) / height, qMax(r.x1, r.x2) / width, qMax(r.y1, r.y2) / height)));
        }
    }
    from.release(places);
    from.release(raw);
    from.unref(page);
    return list;
}

struct Raw {
    void *d;
    void *data;
    qsizetype size;
};

bool place(Okular::TextPage *page, const Okular::TextEntity::List &list)
{
    static_assert(sizeof(Okular::TextPage) == sizeof(void *) && sizeof(Raw) == sizeof(list));
    Okular::TextPage sample(list);
    const auto inside = [](Okular::TextPage *of) { return *reinterpret_cast<Raw **>(of); };
    const Raw *known = reinterpret_cast<const Raw *>(&list);
    Raw *ours = inside(&sample);
    Raw *theirs = inside(page);
    if (ours->data != known->data || ours->size != known->size || theirs->size != page->words(nullptr, Okular::TextPage::AnyPixelTextAreaInclusionBehaviour).size()) {
        return false;
    }
    std::swap(*ours, *theirs);
    return true;
}

enum How { Forgiving, Exact, ExactMarks };

bool skipped(QChar c, How how)
{
    const bool mark = c.isMark() || c.unicode() == 0x640;
    return (mark && how != ExactMarks) || c.category() == QChar::Other_Format;
}

QChar plain(QChar c)
{
    switch (c.unicode()) {
    case 0x622:
    case 0x623:
    case 0x625:
    case 0x671:
        return QChar(0x627);
    case 0x624:
        return QChar(0x648);
    case 0x626:
    case 0x649:
    case 0x6cc:
        return QChar(0x64a);
    case 0x629:
    case 0x6c1:
        return QChar(0x647);
    case 0x6a9:
        return QChar(0x643);
    default:
        return c.unicode() >= 0x660 && c.unicode() <= 0x6f9 && c.isDigit() ? QChar('0' + c.digitValue()) : c;
    }
}

QString fold(const QString &text, How how)
{
    QString kept;
    for (const QChar c : text.normalized(QString::NormalizationForm_KC)) {
        if (!skipped(c, how)) {
            kept += how == Forgiving ? plain(c.toCaseFolded()) : c;
        }
    }
    return kept;
}

bool forArabic(const QString &query)
{
    bool digit = false, latin = false;
    for (const QChar c : query) {
        digit = digit || c.isDigit();
        latin = latin || c.direction() == QChar::DirL;
    }
    return arabic(query) || (digit && !latin);
}

struct Line {
    qsizetype begin, end;
    double left, top, right, bottom;
};

qsizetype cursor(const Okular::TextEntity::List &letters, const QList<Line> &lines, double x, double y)
{
    const Line *line = nullptr;
    double nearest = 0, top = lines.first().top, bottom = lines.first().bottom;
    for (const Line &one : lines) {
        top = qMin(top, one.top);
        bottom = qMax(bottom, one.bottom);
        const double away = 4 * qMax(0.0, qMax(one.top - y, y - one.bottom)) + qMax(0.0, qMax(one.left - x, x - one.right));
        if (!line || away < nearest) {
            line = &one;
            nearest = away;
        }
    }
    if (y < top) {
        return 0;
    }
    if (y > bottom) {
        return letters.size();
    }
    int balance = 0;
    for (qsizetype i = line->begin; i < line->end; i++) {
        const QChar letter = letters.at(i).text().at(0);
        balance += arabic(letter) ? 1 : letter.direction() == QChar::DirL ? -1 : 0;
    }
    if (x > line->right) {
        return balance >= 0 ? line->begin : line->end;
    }
    if (x < line->left) {
        return balance >= 0 ? line->end : line->begin;
    }
    qsizetype best = line->begin;
    nearest = 2;
    for (qsizetype i = line->begin; i < line->end; i++) {
        const auto area = letters.at(i).area();
        const double away = qMax(0.0, qMax(area.left - x, x - area.right));
        if (away < nearest) {
            nearest = away;
            best = i;
        }
    }
    const auto area = letters.at(best).area();
    const QChar letter = letters.at(best).text().at(0);
    const bool right = arabic(letter) || (balance >= 0 && letter.direction() != QChar::DirL && !letter.isDigit());
    const bool after = right ? x < (area.left + area.right) / 2 : x > (area.left + area.right) / 2;
    qsizetype place = best + (after ? 1 : 0);
    while (place > line->begin && place < line->end && letters.at(place).text().at(0).isMark()) {
        place++;
    }
    return place;
}

#ifdef __x86_64__
struct Code {
    uintptr_t target, start = 0, end = 0;
};

int locate(dl_phdr_info *info, size_t, void *data)
{
    Code *code = static_cast<Code *>(data);
    for (int i = 0; i < info->dlpi_phnum; i++) {
        const auto &part = info->dlpi_phdr[i];
        const uintptr_t start = info->dlpi_addr + part.p_vaddr;
        if (part.p_type == PT_LOAD && (part.p_flags & PF_X) && code->target >= start && code->target < start + part.p_memsz) {
            code->start = start;
            code->end = start + part.p_memsz;
            return 1;
        }
    }
    return 0;
}

void redirect(void *from, void *to)
{
    Code code { reinterpret_cast<uintptr_t>(from) };
    if (!dl_iterate_phdr(locate, &code)) {
        return;
    }
    std::vector<uintptr_t> calls;
    for (uintptr_t at = code.start; at + 5 <= code.end; at++) {
        int32_t distance;
        std::memcpy(&distance, reinterpret_cast<const void *>(at + 1), sizeof(distance));
        if (*reinterpret_cast<const unsigned char *>(at) == 0xe8 && at + 5 + distance == code.target) {
            calls.push_back(at);
        }
    }
    if (calls.empty()) {
        return;
    }
    const uintptr_t size = sysconf(_SC_PAGESIZE);
    unsigned char *bridge = nullptr;
    for (uintptr_t step = 1; step < 4096 && !bridge; step++) {
        void *wanted = reinterpret_cast<void *>((code.start & ~(size - 1)) - step * 16 * size);
        void *got = mmap(wanted, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
        if (got == wanted) {
            bridge = static_cast<unsigned char *>(got);
        } else if (got != MAP_FAILED) {
            munmap(got, size);
        }
    }
    if (!bridge) {
        return;
    }
    const unsigned char jump[] = { 0xff, 0x25, 0, 0, 0, 0 };
    std::memcpy(bridge, jump, sizeof(jump));
    std::memcpy(bridge + sizeof(jump), &to, sizeof(to));
    void *first = reinterpret_cast<void *>(code.start & ~(size - 1));
    const size_t length = code.end - reinterpret_cast<uintptr_t>(first);
    if (mprotect(bridge, size, PROT_READ | PROT_EXEC) || mprotect(first, length, PROT_READ | PROT_WRITE | PROT_EXEC)) {
        munmap(bridge, size);
        return;
    }
    for (const uintptr_t at : calls) {
        const int32_t distance = static_cast<int32_t>(reinterpret_cast<intptr_t>(bridge) - static_cast<intptr_t>(at + 5));
        std::memcpy(reinterpret_cast<void *>(at + 1), &distance, sizeof(distance));
    }
    mprotect(first, length, PROT_READ | PROT_EXEC);
}
#else
void redirect(void *, void *)
{
}
#endif

__attribute__((constructor)) void leave()
{
    std::string rest;
    const char *before = getenv("LD_PRELOAD");
    for (const QByteArray &one : QByteArray(before ? before : "").replace(' ', ':').split(':')) {
        if (!one.isEmpty() && !one.endsWith("/libokular-arabic.so")) {
            rest += (rest.empty() ? "" : ":") + one.toStdString();
        }
    }
    if (rest.empty()) {
        unsetenv("LD_PRELOAD");
    } else {
        setenv("LD_PRELOAD", rest.c_str(), 1);
    }
}

void remember(const void *document, const QString &path, const QByteArray &password)
{
    QMutexLocker locked(&lock);
    auto source = std::make_shared<Source>();
    source->path = path;
    source->password = password;
    documents.insert(document, source);
}
}

namespace Poppler
{
std::unique_ptr<Document> Document::load(const QString &path, const QByteArray &owner, const QByteArray &user)
{
    static const auto call = real<std::unique_ptr<Document> (*)(const QString &, const QByteArray &, const QByteArray &)>("_ZN7Poppler8Document4loadERK7QStringRK10QByteArrayS6_");
    auto document = call(path, owner, user);
    static const bool visible = [] {
        bool done = false;
        dl_iterate_phdr(show, &done);
        return done;
    }();
    if (document && visible && reader().ready) {
        static const bool once = [] {
            for (const char *name : { "_ZN6Okular4Page11setTextPageEPNS_8TextPageE", FIND }) {
                void *theirs = real<void *>(name), *ours = dlsym(RTLD_DEFAULT, name);
                if (theirs && ours && theirs != ours) {
                    redirect(theirs, ours);
                }
            }
            return true;
        }();
        Q_UNUSED(once)
        remember(document.get(), path, user.isEmpty() ? owner : user);
    }
    return document;
}

bool Document::unlock(const QByteArray &owner, const QByteArray &user)
{
    static const auto call = real<bool (*)(Document *, const QByteArray &, const QByteArray &)>("_ZN7Poppler8Document6unlockERK10QByteArrayS3_");
    const bool locked = call(this, owner, user);
    QMutexLocker held(&lock);
    if (!locked && documents.contains(this)) {
        documents[this]->password = user.isEmpty() ? owner : user;
    }
    return locked;
}

Document::~Document()
{
    static const auto call = real<void (*)(Document *)>("_ZN7Poppler8DocumentD1Ev");
    {
        QMutexLocker held(&lock);
        documents.remove(this);
    }
    call(this);
}

Page::~Page()
{
    static const auto call = real<void (*)(Page *)>("_ZN7Poppler4PageD1Ev");
    {
        QMutexLocker held(&lock);
        pages.remove(this);
    }
    call(this);
}

std::unique_ptr<Page> Document::page(int number) const
{
    static const auto call = real<std::unique_ptr<Page> (*)(const Document *, int)>("_ZNK7Poppler8Document4pageEi");
    auto page = call(this, number);
    QMutexLocker held(&lock);
    if (page && documents.contains(this)) {
        pages.insert(page.get(), {documents.value(this), number});
    }
    return page;
}

std::vector<std::unique_ptr<TextBox>> Page::textList(Rotation rotation, ShouldAbortQueryFunc stop, const QVariant &closure) const
{
    static const auto call = real<std::vector<std::unique_ptr<TextBox>> (*)(const Page *, Rotation, ShouldAbortQueryFunc, const QVariant &)>("_ZNK7Poppler4Page8textListENS0_8RotationEPFbRK8QVariantES4_");
    auto words = call(this, rotation, stop, closure);
    static const auto text = real<QString (*)(const TextBox *)>("_ZNK7Poppler7TextBox4textEv");
    pending.reset();
    fresh = true;
    bool found = false;
    for (const auto &word : words) {
        found = found || arabic(text(word.get()));
    }
    QMutexLocker held(&lock);
    if (found && pages.contains(this)) {
        const auto [source, number] = pages.value(this);
        auto list = read(source, number);
        if (!list.isEmpty()) {
            pending = std::make_unique<Okular::TextEntity::List>(std::move(list));
        }
    }
    return words;
}
}

namespace Okular
{
void TextPage::append(const QString &text, const NormalizedRect &area)
{
    static const auto call = real<void (*)(TextPage *, const QString &, const NormalizedRect &)>("_ZN6Okular8TextPage6appendERK7QStringRKNS_14NormalizedRectE");
    if (fresh) {
        fresh = false;
        QMutexLocker held(&lock);
        ready.remove(this);
        if (pending) {
            ready.insert(this, *pending);
            pending.reset();
        }
    }
    call(this, text, area);
}

void Page::setTextPage(TextPage *text)
{
    static const auto call = real<void (*)(Page *, TextPage *)>("_ZN6Okular4Page11setTextPageEPNS_8TextPageE");
    call(this, text);
    QMutexLocker held(&lock);
    ours.remove(this);
    if (text && ready.contains(text) && place(text, ready.take(text))) {
        ours.insert(this, std::make_shared<Text>());
    }
}

RegularAreaRect *Page::findText(int id, const QString &query, SearchDirection direction, Qt::CaseSensitivity sensitivity, const RegularAreaRect *last) const
{
    static const auto call = real<RegularAreaRect *(*)(const Page *, int, const QString &, SearchDirection, Qt::CaseSensitivity, const RegularAreaRect *)>(FIND);
    QMutexLocker held(&lock);
    const auto text = ours.value(this);
    const QString normal = query.normalized(QString::NormalizationForm_KC);
    How how = Forgiving;
    if (sensitivity == Qt::CaseSensitive) {
        how = std::any_of(normal.begin(), normal.end(), [](QChar c) { return c.isMark() || c.unicode() == 0x640; }) ? ExactMarks : Exact;
    }
    const QString wanted = fold(normal, how);
    if (!text || wanted.isEmpty() || !forArabic(normal)) {
        held.unlock();
        return call(this, id, query, direction, sensitivity, last);
    }
    if (last && last->isNull()) {
        return nullptr;
    }
    const TextEntity::List letters = words(nullptr, TextPage::AnyPixelTextAreaInclusionBehaviour);
    Folded &folded = text->folded[how];
    if (!folded.ready) {
        for (qsizetype i = 0; i < letters.size(); i++) {
            const QString kept = fold(letters.at(i).text(), how);
            folded.letters += kept;
            folded.places.insert(folded.places.size(), kept.size(), i);
        }
        folded.ready = true;
    }
    const auto before = text->found.constFind(id);
    const bool first = before == text->found.constEnd();
    const auto position = [&](qsizetype letter) { return std::lower_bound(folded.places.begin(), folded.places.end(), letter) - folded.places.begin(); };
    qsizetype at = -1;
    if (direction == FromTop || (direction == NextResult && first)) {
        at = folded.letters.indexOf(wanted);
    } else if (direction == NextResult) {
        at = folded.letters.indexOf(wanted, position(before->end));
    } else {
        const qsizetype stop = direction == PreviousResult && !first ? position(before->begin) : folded.letters.size();
        at = stop >= wanted.size() ? folded.letters.lastIndexOf(wanted, stop - wanted.size()) : -1;
    }
    if (at < 0) {
        text->found.remove(id);
        return nullptr;
    }
    const qsizetype begin = folded.places.at(at);
    qsizetype end = folded.places.at(at + wanted.size() - 1) + 1;
    while (end < letters.size() && letters.at(end).text().at(0).isMark()) {
        end++;
    }
    text->found.insert(id, { begin, end });
    auto *area = new RegularAreaRect;
    for (qsizetype i = begin; i < end; i++) {
        area->append(letters.at(i).area());
    }
    area->simplify();
    return area;
}

std::unique_ptr<RegularAreaRect> Page::textArea(const TextSelection &selection) const
{
    static const auto call = real<std::unique_ptr<RegularAreaRect> (*)(const Page *, const TextSelection &)>("_ZNK6Okular4Page8textAreaERKNS_13TextSelectionE");
    {
        QMutexLocker held(&lock);
        if (!ours.contains(this)) {
            return call(this, selection);
        }
    }
    if (rotation() != Rotation0) {
        return call(this, selection);
    }
    const TextEntity::List letters = words(nullptr, TextPage::AnyPixelTextAreaInclusionBehaviour);
    QList<Line> lines;
    bool open = false;
    for (qsizetype i = 0; i < letters.size(); i++) {
        const auto area = letters.at(i).area();
        const QString text = letters.at(i).text();
        if (text.isEmpty()) {
            return call(this, selection);
        }
        if (!open) {
            lines.append({ i, i, area.left, area.top, area.right, area.bottom });
        }
        Line &line = lines.last();
        line.end = i + 1;
        line.left = qMin(line.left, area.left);
        line.top = qMin(line.top, area.top);
        line.right = qMax(line.right, area.right);
        line.bottom = qMax(line.bottom, area.bottom);
        open = !text.endsWith(QLatin1Char('\n'));
    }
    auto area = std::make_unique<RegularAreaRect>();
    if (lines.isEmpty()) {
        return area;
    }
    const NormalizedPoint from = selection.start(), to = selection.end();
    qsizetype first = cursor(letters, lines, from.x, from.y), last = cursor(letters, lines, to.x, to.y);
    if (first > last) {
        std::swap(first, last);
    }
    for (; first < last; first++) {
        area->appendShape(letters.at(first).area(), MergeSide(totalOrientation()));
    }
    return area;
}
}
