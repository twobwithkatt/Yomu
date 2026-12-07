#include "FakeNetwork.h"
#include "TestEpub.h"
#include "app/AppSettings.h"
#include "app/LibraryService.h"
#include "app/ReaderSession.h"
#include "app/SyncService.h"
#include "drive/DriveClient.h"
#include "sync/SyncDocument.h"
#include "library/Database.h"
#include "reader/ContentRegistry.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace yomu;

class TestReaderSession : public QObject
{
    Q_OBJECT
private:
    struct Env {
        QTemporaryDir dir;
        Database db;
        std::unique_ptr<AppSettings> settings;
        std::unique_ptr<LibraryService> lib;
        QString key;
        Env()
        {
            db.open(QStringLiteral(":memory:"));
            settings = std::make_unique<AppSettings>(new QSettings(dir.filePath(QStringLiteral("s.ini")), QSettings::IniFormat));
            lib = std::make_unique<LibraryService>(&db, settings.get(), nullptr, dir.filePath(QStringLiteral("data")));
            test::EpubBuilder b;
            b.title(QStringLiteral("Sample")).author(QStringLiteral("Writer"));
            b.chapter(QStringLiteral("First"), QStringLiteral("<p>%1</p>").arg(QString(100, QLatin1Char('a'))));
            b.chapter(QStringLiteral("Second"), QStringLiteral("<p id='mid'>Con mèo trèo cây cau. %1</p>").arg(QString(80, QLatin1Char('b'))));
            b.chapter(QStringLiteral("Third"), QStringLiteral("<p>%1 <a href='ch1.xhtml'>back</a></p>").arg(QString(100, QLatin1Char('c'))));
            const QString path = dir.filePath(QStringLiteral("b.epub"));
            b.writeTo(path);
            key = lib->importFile(path);
        }
        std::unique_ptr<ReaderSession> session()
        {
            auto s = std::make_unique<ReaderSession>();
            s->setLibrary(lib.get());
            s->setSettings(settings.get());
            return s;
        }
    };

    static QJsonObject parse(const QString &json) { return QJsonDocument::fromJson(json.toUtf8()).object(); }

private Q_SLOTS:
    void opensAtStartWithoutProgress()
    {
        Env env;
        auto s = env.session();
        QSignalSpy requested(s.get(), &ReaderSession::chapterRequested);
        s->setBookKey(env.key);
        QCOMPARE(s->status(), QStringLiteral("ready"));
        QCOMPARE(s->title(), QStringLiteral("Sample"));
        QCOMPARE(s->author(), QStringLiteral("Writer"));
        QCOMPARE(s->spineCount(), 3);
        QCOMPARE(s->toc().size(), qsizetype(3));
        QCOMPARE(requested.count(), 1);
        const QUrl url = requested.at(0).at(0).toUrl();
        QCOMPARE(url, ContentRegistry::urlFor(env.key, QStringLiteral("OEBPS/text/ch1.xhtml")));
        QVERIFY(ContentRegistry::instance().hasBook(env.key));
        const QJsonObject init = parse(s->jsReady(url.toString()));
        QCOMPARE(init.value(QStringLiteral("spine")).toInt(), 0);
        QCOMPARE(init.value(QStringLiteral("target")).toObject().value(QStringLiteral("type")).toString(), QStringLiteral("start"));
        QVERIFY(init.value(QStringLiteral("css")).toString().contains(QStringLiteral("--yomu-columns")));
        QVERIFY(env.db.book(env.key)->lastOpenedAt > 0);
        s->close();
        QVERIFY(!ContentRegistry::instance().hasBook(env.key));
    }

    void notDownloadedIsAnError()
    {
        Env env;
        auto s = env.session();
        s->setBookKey(QStringLiteral("unknown"));
        QCOMPARE(s->status(), QStringLiteral("error"));
        QVERIFY(!s->errorString().isEmpty());
    }

    void resumesSavedProgress()
    {
        Env env;
        ReadingProgress p;
        p.bookKey = env.key;
        p.locator = {1, 42, 0.5};
        p.percent = 0.5;
        p.updatedAt = 1;
        QVERIFY(env.db.saveProgress(p));
        auto s = env.session();
        QSignalSpy requested(s.get(), &ReaderSession::chapterRequested);
        s->setBookKey(env.key);
        QCOMPARE(requested.at(0).at(0).toUrl(), ContentRegistry::urlFor(env.key, QStringLiteral("OEBPS/text/ch2.xhtml")));
        const QJsonObject target = parse(s->jsReady(requested.at(0).at(0).toUrl().toString())).value(QStringLiteral("target")).toObject();
        QCOMPARE(target.value(QStringLiteral("type")).toString(), QStringLiteral("offset"));
        QCOMPARE(target.value(QStringLiteral("offset")).toInt(), 42);
        QCOMPARE(s->currentSpine(), 1);
        QCOMPARE(s->chapterTitle(), QStringLiteral("Second"));
    }

    void relocationSavesProgress()
    {
        Env env;
        auto s = env.session();
        s->setBookKey(env.key);
        s->jsReady(s->chapterUrl(0).toString());
        QSignalSpy loc(s.get(), &ReaderSession::locationChanged);
        s->jsRelocated(1, 20, 60, 0, 3);
        QCOMPARE(loc.count(), 1);
        QCOMPARE(s->currentSpine(), 1);
        QCOMPARE(s->page(), 0);
        QCOMPARE(s->pageCount(), 3);
        QVERIFY(s->percent() > 0.3 && s->percent() < 0.7);
        QVERIFY(test::waitFor([&] { return env.db.progress(env.key).has_value(); }, 3000));
        const auto p = env.db.progress(env.key);
        QCOMPARE(p->locator.spine, 1);
        QCOMPARE(p->locator.charOffset, 20);
        QCOMPARE(p->device, env.settings->deviceName());
        QCOMPARE(env.lib->model()->getByKey(env.key).value(QStringLiteral("status")).toString(), QStringLiteral("reading"));

        // Last page of the last chapter counts as 100 %.
        s->jsRelocated(2, 90, 105, 2, 3);
        QVERIFY(s->atEnd());
        QCOMPARE(s->percent(), 1.0);
        s->jsRelocated(0, 0, 10, 0, 3);
        QVERIFY(s->atStart());
    }

    void navigationProtocol()
    {
        Env env;
        auto s = env.session();
        s->setBookKey(env.key);
        s->jsReady(s->chapterUrl(0).toString());
        s->jsRelocated(0, 0, 50, 0, 2);
        QSignalSpy requested(s.get(), &ReaderSession::chapterRequested);
        QSignalSpy commands(s.get(), &ReaderSession::command);

        s->nextPage();
        QCOMPARE(commands.count(), 1);
        QVERIFY(commands.last().at(0).toString().contains(QStringLiteral("yomu.next()")));

        // Same chapter: a goTo command, no reload.
        s->goToLocation(0, 70);
        QCOMPARE(requested.count(), 0);
        QVERIFY(commands.last().at(0).toString().contains(QStringLiteral("yomu.goTo({\"offset\":70,\"type\":\"offset\"})")));

        // Boundary forward -> next chapter from its start.
        s->jsBoundary(1);
        QCOMPARE(requested.count(), 1);
        QCOMPARE(requested.last().at(0).toUrl(), s->chapterUrl(1));
        QCOMPARE(parse(s->jsReady(s->chapterUrl(1).toString())).value(QStringLiteral("target")).toObject().value(QStringLiteral("type")).toString(),
                 QStringLiteral("start"));
        s->jsRelocated(1, 0, 10, 0, 2);

        // Boundary backward -> previous chapter at its end.
        s->jsBoundary(-1);
        QCOMPARE(requested.last().at(0).toUrl(), s->chapterUrl(0));
        QCOMPARE(parse(s->jsReady(s->chapterUrl(0).toString())).value(QStringLiteral("target")).toObject().value(QStringLiteral("type")).toString(),
                 QStringLiteral("end"));

        // TOC with fragment.
        s->jsRelocated(0, 90, 100, 1, 2);
        s->goToToc(2);
        QCOMPARE(requested.last().at(0).toUrl(), s->chapterUrl(2));
        s->goToSpine(1, QStringLiteral("mid"));
        const QJsonObject t = parse(s->jsReady(s->chapterUrl(1).toString())).value(QStringLiteral("target")).toObject();
        QCOMPARE(t.value(QStringLiteral("type")).toString(), QStringLiteral("fragment"));
        QCOMPARE(t.value(QStringLiteral("id")).toString(), QStringLiteral("mid"));

        // Out of range is clamped / ignored.
        s->goToToc(99);
        s->goToSpine(99);
        QCOMPARE(requested.last().at(0).toUrl(), s->chapterUrl(2));
    }

    void goToPercent()
    {
        Env env;
        auto s = env.session();
        s->setBookKey(env.key);
        s->jsReady(s->chapterUrl(0).toString());
        QSignalSpy requested(s.get(), &ReaderSession::chapterRequested);
        s->goToPercent(0.99);
        QCOMPARE(requested.count(), 1);
        QCOMPARE(requested.last().at(0).toUrl(), s->chapterUrl(2));
        QCOMPARE(s->fractionOfSpine(0), 0.0);
        QVERIFY(s->fractionOfSpine(1) > 0.0);
        QCOMPARE(s->chapterTitleAt(0.99), QStringLiteral("Third"));
    }

    void links()
    {
        Env env;
        auto s = env.session();
        s->setBookKey(env.key);
        s->jsReady(s->chapterUrl(2).toString());
        QSignalSpy external(s.get(), &ReaderSession::externalLinkRequested);
        QSignalSpy requested(s.get(), &ReaderSession::chapterRequested);
        QVERIFY(s->openLink(QUrl(QStringLiteral("https://example.com/"))));
        QCOMPARE(external.count(), 1);
        QVERIFY(s->openLink(QUrl(QStringLiteral("javascript:alert(1)"))));
        QCOMPARE(external.count(), 1); // never forwarded
        QVERIFY(s->openLink(ContentRegistry::urlFor(env.key, QStringLiteral("OEBPS/text/ch2.xhtml"), QStringLiteral("mid"))));
        QCOMPARE(requested.count(), 1);
        QVERIFY(s->openLink(ContentRegistry::urlFor(QStringLiteral("other"), QStringLiteral("x.xhtml"))));
        QCOMPARE(requested.count(), 1);
    }

    void bookmarks()
    {
        Env env;
        auto s = env.session();
        s->setBookKey(env.key);
        s->jsReady(s->chapterUrl(1).toString());
        s->jsRelocated(1, 0, 30, 0, 2);
        QVERIFY(!s->isBookmarked());
        s->toggleBookmark();
        QVERIFY(s->isBookmarked());
        QCOMPARE(s->bookmarks().size(), qsizetype(1));
        const QVariantMap bm = s->bookmarks().first().toMap();
        QVERIFY(bm.value(QStringLiteral("label")).toString().startsWith(QStringLiteral("Con mèo")));
        QCOMPARE(bm.value(QStringLiteral("chapter")).toString(), QStringLiteral("Second"));
        QCOMPARE(env.db.bookmarks(env.key).size(), qsizetype(1));

        // Next page: not bookmarked there.
        s->jsRelocated(1, 30, 60, 1, 2);
        QVERIFY(!s->isBookmarked());
        s->addBookmark();
        QCOMPARE(s->bookmarks().size(), qsizetype(2));

        QSignalSpy requested(s.get(), &ReaderSession::chapterRequested);
        QSignalSpy commands(s.get(), &ReaderSession::command);
        s->goToBookmark(bm.value(QStringLiteral("id")).toString());
        QVERIFY(commands.last().at(0).toString().contains(QStringLiteral("\"offset\":0")));

        s->jsRelocated(1, 0, 30, 0, 2);
        s->toggleBookmark(); // removes
        QVERIFY(!s->isBookmarked());
        QCOMPARE(s->bookmarks().size(), qsizetype(1));
        QCOMPARE(env.db.bookmarks(env.key).size(), qsizetype(1));
        QCOMPARE(env.db.bookmarks(env.key, true).size(), qsizetype(2)); // tombstone kept for sync
    }

    void highlights()
    {
        Env env;
        auto s = env.session();
        s->setBookKey(env.key);
        s->jsReady(s->chapterUrl(1).toString());
        QSignalSpy sel(s.get(), &ReaderSession::selectionChanged);
        QSignalSpy commands(s.get(), &ReaderSession::command);

        // Empty selection is ignored.
        s->jsSelection(1, 5, 5, QString(), 0, 0, 0, 0);
        QCOMPARE(sel.count(), 0);
        QVERIFY(s->highlightSelection(QStringLiteral("yellow")).isEmpty());

        s->jsSelection(1, 0, 7, QStringLiteral("Con mèo"), 10, 20, 30, 40);
        QCOMPARE(sel.count(), 1);
        QCOMPARE(s->selection().value(QStringLiteral("x")).toDouble(), 10.0);
        const QString id = s->highlightSelection(QStringLiteral("green"), QStringLiteral("cute"));
        QVERIFY(!id.isEmpty());
        QVERIFY(s->selection().isEmpty());
        QCOMPARE(env.db.highlights(env.key).size(), qsizetype(1));
        QCOMPARE(env.db.highlights(env.key).first().color, QStringLiteral("green"));
        QVERIFY(commands.last().at(0).toString().contains(QStringLiteral("yomu.setHighlights")));

        // Overlapping selection merges into one highlight spanning both.
        s->jsSelection(1, 4, 12, QStringLiteral("mèo trèo"), 0, 0, 1, 1);
        const QString merged = s->highlightSelection(QStringLiteral("blue"));
        const auto all = env.db.highlights(env.key);
        QCOMPARE(all.size(), qsizetype(1));
        QCOMPARE(all.first().id, merged);
        QCOMPARE(all.first().start, 0);
        QCOMPARE(all.first().end, 12);
        QCOMPARE(all.first().text, QStringLiteral("Con mèo trèo"));
        QCOMPARE(all.first().note, QStringLiteral("cute"));

        // Highlights for the chapter are delivered on load.
        const QJsonArray hl = parse(s->jsReady(s->chapterUrl(1).toString())).value(QStringLiteral("highlights")).toArray();
        QCOMPARE(hl.size(), qsizetype(1));
        QCOMPARE(hl.at(0).toObject().value(QStringLiteral("end")).toInt(), 12);

        s->updateHighlight(merged, QStringLiteral("pink"), QStringLiteral("note 2"));
        QCOMPARE(env.db.highlights(env.key).first().color, QStringLiteral("pink"));
        QCOMPARE(s->highlight(merged).value(QStringLiteral("note")).toString(), QStringLiteral("note 2"));
        s->updateHighlight(merged, QStringLiteral("not-a-color"), QStringLiteral("n"));
        QCOMPARE(env.db.highlights(env.key).first().color, QStringLiteral("pink"));
        QCOMPARE(s->highlights().size(), qsizetype(1));
        QCOMPARE(s->highlights().first().toMap().value(QStringLiteral("chapter")).toString(), QStringLiteral("Second"));

        s->removeHighlight(merged);
        QVERIFY(env.db.highlights(env.key).isEmpty());
        QVERIFY(s->highlights().isEmpty());
        QVERIFY(s->highlight(merged).isEmpty());
    }

    void search()
    {
        Env env;
        auto s = env.session();
        s->setBookKey(env.key);
        s->search(QStringLiteral("meo treo"));
        QCOMPARE(s->searchResults().size(), qsizetype(1));
        const QVariantMap hit = s->searchResults().first().toMap();
        QCOMPARE(hit.value(QStringLiteral("spine")).toInt(), 1);
        QCOMPARE(hit.value(QStringLiteral("match")).toString(), QStringLiteral("mèo trèo"));
        QCOMPARE(hit.value(QStringLiteral("chapter")).toString(), QStringLiteral("Second"));
        s->clearSearch();
        QVERIFY(s->searchResults().isEmpty());
        s->search(QStringLiteral("   "));
        QVERIFY(s->searchResults().isEmpty());
    }

    void styleChangesAreSentToPage()
    {
        Env env;
        auto s = env.session();
        s->setBookKey(env.key);
        s->jsReady(s->chapterUrl(0).toString());
        QSignalSpy commands(s.get(), &ReaderSession::command);
        QSignalSpy style(s.get(), &ReaderSession::styleChanged);
        env.settings->setFontSize(30);
        QCOMPARE(style.count(), 1);
        QVERIFY(commands.last().at(0).toString().startsWith(QStringLiteral("window.yomu && yomu.setStyle(")));
        QVERIFY(s->userCss().contains(QStringLiteral("font-size:30px")));
        QCOMPARE(ContentRegistry::instance().userCss(), s->userCss());
        s->setViewportWidth(1600);
        s->setViewportHeight(900);
        QVERIFY(s->userCss().contains(QStringLiteral("--yomu-columns:1"))); // 30px text: one column
        QVERIFY(s->sidePadding() > 0);                                       // with a capped measure
        env.settings->setFontSize(19);
        QVERIFY(s->userCss().contains(QStringLiteral("--yomu-columns:2")));
        env.settings->setPageAnimation(false);
        QVERIFY(commands.last().at(0).toString().contains(QStringLiteral("setAnimation(false)")));
    }

    void openingDoesNotRefreshProgressTimestamp()
    {
        // A stale device must not "win" the sync just by opening the book.
        Env env;
        ReadingProgress p;
        p.bookKey = env.key;
        p.locator = {1, 42, 0.5};
        p.percent = 0.5;
        p.updatedAt = 100;
        p.device = QStringLiteral("old");
        QVERIFY(env.db.saveProgress(p));
        auto s = env.session();
        s->setBookKey(env.key);
        s->jsReady(s->chapterUrl(1).toString());
        s->jsRelocated(1, 30, 70, 0, 3);   // restored page (contains offset 42)
        s->jsRelocated(1, 35, 75, 0, 3);   // re-layout after fonts load, same page
        QTest::qWait(700);
        QCOMPARE(env.db.progress(env.key)->updatedAt, 100);
        QCOMPARE(env.db.progress(env.key)->device, QStringLiteral("old"));
        // Turning the page is reading: now it is saved.
        s->jsRelocated(1, 75, 110, 1, 3);
        QVERIFY(test::waitFor([&] { return env.db.progress(env.key)->updatedAt > 100; }, 3000));
        QCOMPARE(env.db.progress(env.key)->locator.charOffset, 75);
        // ...and from then on every move is saved, even back to the first page.
        s->jsRelocated(1, 30, 70, 0, 3);
        QVERIFY(test::waitFor([&] { return env.db.progress(env.key)->locator.charOffset == 30; }, 3000));
    }

    void remotePositionIsOffered()
    {
        Env env;
        auto s = env.session();
        s->setBookKey(env.key);
        s->jsReady(s->chapterUrl(0).toString());
        s->jsRelocated(0, 0, 40, 0, 3);
        QVERIFY(s->remotePosition().isEmpty());

        // A sync brought a newer position from another device.
        ReadingProgress remote;
        remote.bookKey = env.key;
        remote.locator = {2, 50, 0.5};
        remote.percent = 0.8;
        remote.updatedAt = nowMs() + 1000;
        remote.device = QStringLiteral("Laptop");
        QVERIFY(env.db.saveProgress(remote));
        QSignalSpy offered(s.get(), &ReaderSession::remotePositionChanged);
        s->checkRemoteProgress();
        QCOMPARE(offered.count(), 1);
        const QVariantMap rp = s->remotePosition();
        QCOMPARE(rp.value(QStringLiteral("device")).toString(), QStringLiteral("Laptop"));
        QCOMPARE(rp.value(QStringLiteral("percent")).toDouble(), 0.8);
        QCOMPARE(rp.value(QStringLiteral("chapter")).toString(), QStringLiteral("Third"));
        // Asking again for the same remote update doesn't re-offer after a decision.
        s->dismissRemotePosition();
        QVERIFY(s->remotePosition().isEmpty());
        s->checkRemoteProgress();
        QVERIFY(s->remotePosition().isEmpty());

        // A later update is offered again; accepting navigates there.
        remote.updatedAt += 1000;
        remote.locator = {2, 90, 0.9};
        QVERIFY(env.db.saveProgress(remote));
        s->checkRemoteProgress();
        QVERIFY(!s->remotePosition().isEmpty());
        QSignalSpy requested(s.get(), &ReaderSession::chapterRequested);
        s->acceptRemotePosition();
        QVERIFY(s->remotePosition().isEmpty());
        QCOMPARE(requested.count(), 1);
        QCOMPARE(requested.at(0).at(0).toUrl(), s->chapterUrl(2));
        const QJsonObject target = parse(s->jsReady(s->chapterUrl(2).toString())).value(QStringLiteral("target")).toObject();
        QCOMPARE(target.value(QStringLiteral("offset")).toInt(), 90);
    }

    void remotePositionIgnoredWhenIrrelevant()
    {
        Env env;
        auto s = env.session();
        s->setBookKey(env.key);
        s->jsReady(s->chapterUrl(1).toString());
        s->jsRelocated(1, 100, 140, 1, 3);
        ReadingProgress p;
        p.bookKey = env.key;
        p.percent = 0.5;
        // Same place on another device.
        p.locator = {1, 150, 0.5};
        p.updatedAt = nowMs() + 1000;
        p.device = QStringLiteral("Laptop");
        QVERIFY(env.db.saveProgress(p));
        s->checkRemoteProgress();
        QVERIFY(s->remotePosition().isEmpty());
        // Our own device name (e.g. an older write from this machine).
        p.locator = {2, 10, 0.1};
        p.updatedAt += 1000;
        p.device = env.settings->deviceName();
        QVERIFY(env.db.saveProgress(p));
        s->checkRemoteProgress();
        QVERIFY(s->remotePosition().isEmpty());
        // Older than our last local save.
        QVERIFY(test::waitFor([&] { return env.db.progress(env.key)->device == env.settings->deviceName(); }, 3000));
        s->jsRelocated(1, 140, 180, 2, 3);
        QVERIFY(test::waitFor([&] { return env.db.progress(env.key)->locator.charOffset == 140; }, 3000));
        s->checkRemoteProgress();
        QVERIFY(s->remotePosition().isEmpty());
    }

    void openingSyncsAndOffersNewerPositionFromCloud()
    {
        Env env;
        // Local: read up to chapter 1 a while ago.
        ReadingProgress local;
        local.bookKey = env.key;
        local.locator = {0, 10, 0.1};
        local.percent = 0.05;
        local.updatedAt = 1000;
        local.device = env.settings->deviceName();
        QVERIFY(env.db.saveProgress(local));
        // Cloud: another device read further, later.
        SyncDocument cloud;
        ReadingProgress far = local;
        far.locator = {2, 60, 0.6};
        far.percent = 0.85;
        far.updatedAt = 5000;
        far.device = QStringLiteral("Work PC");
        cloud.books[env.key].progress = far;
        test::FakeNam nam;
        nam.route("GET", QStringLiteral("spaces=appDataFolder"), {200, R"({"files":[{"id":"S1","name":"yomu-sync.json"}]})"});
        nam.route("GET", QStringLiteral("/files/S1"), {200, cloud.toJson()});
        drive::DriveClient client(&nam);
        SyncService sync(&env.db, env.settings.get(), &client);
        sync.setEnabled(true);

        auto s = env.session();
        s->setSync(&sync);
        s->setBookKey(env.key); // opens at the local position and syncs right away
        QCOMPARE(s->currentSpine(), 0);
        QVERIFY(test::waitFor([&] { return !s->remotePosition().isEmpty(); }, 3000));
        QCOMPARE(s->remotePosition().value(QStringLiteral("device")).toString(), QStringLiteral("Work PC"));
        QCOMPARE(s->remotePosition().value(QStringLiteral("spine")).toInt(), 2);
        // The cloud position was not overwritten by the act of opening the book.
        s->jsReady(s->chapterUrl(0).toString());
        s->jsRelocated(0, 0, 40, 0, 3);
        QTest::qWait(600);
        QCOMPARE(env.db.progress(env.key)->device, QStringLiteral("Work PC"));
    }

    void tapAndKeySignals()
    {
        Env env;
        auto s = env.session();
        QSignalSpy taps(s.get(), &ReaderSession::tapped);
        QSignalSpy keys(s.get(), &ReaderSession::keyPressed);
        QSignalSpy hl(s.get(), &ReaderSession::highlightTapped);
        s->jsTap(QStringLiteral("center"));
        s->jsKey(QStringLiteral("Escape"));
        s->jsHighlightTapped(QStringLiteral("id"), 1, 2, 3, 4);
        QCOMPARE(taps.at(0).at(0).toString(), QStringLiteral("center"));
        QCOMPARE(keys.at(0).at(0).toString(), QStringLiteral("Escape"));
        QCOMPARE(hl.at(0).at(0).toString(), QStringLiteral("id"));
    }
};

QTEST_MAIN(TestReaderSession)
#include "tst_readersession.moc"
