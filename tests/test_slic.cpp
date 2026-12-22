// Tests for the SLIC algorithm layer (src/slic.cpp). Nothing here touches the
// widget code: slic.cpp depends only on QImage and QtConcurrent, which is the
// separation the project is built around.
#include <QtTest>
#include <QImage>
#include <QSet>

#include <cmath>

#include "slic.h"

namespace {

// LAB components are floats derived through a chain of doubles; comparing them
// needs a tolerance, and qFuzzyCompare is useless near zero, which is exactly
// where the neutral-colour cases land.
void compareLab(float actual, float expected, float tolerance, const char* what)
{
    if (std::abs(actual - expected) > tolerance) {
        QFAIL(qPrintable(QStringLiteral("%1: expected %2, got %3")
                             .arg(QString::fromLatin1(what))
                             .arg(expected)
                             .arg(actual)));
    }
}

QImage solidImage(int width, int height, QRgb colour)
{
    QImage image(width, height, QImage::Format_RGB32);
    image.fill(colour);
    return image;
}

// A label field split down the middle: the left half is cluster 0, the right
// half cluster 1. Lets the renderers be tested without running kMeans.
SLICOutput verticalSplit(int width, int height)
{
    SLICOutput output;
    output.width = width;
    output.height = height;
    output.labels.resize(static_cast<size_t>(width) * height);

    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            output.labels[static_cast<size_t>(y) * width + x] = (x < width / 2) ? 0 : 1;
        }
    }

    return output;
}

} // namespace

class TestSlic : public QObject
{
    Q_OBJECT

private slots:
    void configRoundTripsThroughTheSetter();

    void centerGridCountFollowsTheSeedingGrid_data();
    void centerGridCountFollowsTheSeedingGrid();

    void neutralColoursHaveNoChroma_data();
    void neutralColoursHaveNoChroma();
    void primariesMatchReferenceLab_data();
    void primariesMatchReferenceLab();

    void convertRGBtoLABIsRowMajor();

    void applyRejectsUnusableInput_data();
    void applyRejectsUnusableInput();
    void applyLabelsEveryPixelWithinTheCenterCount();
    void applyIsDeterministic();
    void applyWithoutIterationsAssignsNothing();
    void applyKeepsTwoColourBlocksApart();

    void drawBoundariesMarksTheSeamAndNothingElse();
    void drawBoundariesLeavesTheOriginalAlone();
    void drawBoundariesRejectsAMismatchedImage();

    void fillAverageColourAveragesPerLabel();
    void fillAverageColourKeepsUnlabelledPixels();
    void fillAverageColourLeavesTheOriginalAlone();
    void fillAverageColourRejectsAMismatchedImage();

    void renderersWriteEveryRowOfASharedImage();
};

// The SLICConfig constructor takes (iterations, spacing, compactness, ...)
// while the members are declared in a different order, so a careless edit can
// silently transpose two of them.
void TestSlic::configRoundTripsThroughTheSetter()
{
    SLIC slic;
    slic.setConfig(SLICConfig(7, 11, 13.5, true, true));

    const SLICConfig config = slic.getConfig();

    QCOMPARE(config.iterations, 7u);
    QCOMPARE(config.spacing, 11u);
    QCOMPARE(config.compactness, 13.5);
    QCOMPARE(config.showBoundaries, true);
    QCOMPARE(config.fillAverage, true);

    QCOMPARE(SLICConfig().iterations, 0u);
    QCOMPARE(SLICConfig().fillAverage, false);
}

void TestSlic::centerGridCountFollowsTheSeedingGrid_data()
{
    QTest::addColumn<int>("extent");
    QTest::addColumn<int>("spacing");
    QTest::addColumn<int>("expected");

    // Centers sit at spacing/2, spacing/2 + spacing, ... while below extent.
    QTest::newRow("100 by 10 -> 5,15,...,95") << 100 << 10 << 10;
    QTest::newRow("7 by 3 -> 1,4") << 7 << 3 << 2;
    QTest::newRow("1 by 1 -> 0") << 1 << 1 << 1;

    // The first center already falls outside, so the grid is empty.
    QTest::newRow("extent equals the half step") << 5 << 10 << 0;
    QTest::newRow("extent below the half step") << 3 << 10 << 0;
    QTest::newRow("extent just past it") << 6 << 10 << 1;

    QTest::newRow("zero extent") << 0 << 10 << 0;
    QTest::newRow("zero spacing") << 100 << 0 << 0;
    QTest::newRow("negative spacing") << 100 << -5 << 0;
}

void TestSlic::centerGridCountFollowsTheSeedingGrid()
{
    QFETCH(int, extent);
    QFETCH(int, spacing);
    QFETCH(int, expected);

    QCOMPARE(centerGridCount(extent, spacing), expected);
}

void TestSlic::neutralColoursHaveNoChroma_data()
{
    QTest::addColumn<int>("grey");
    QTest::addColumn<float>("lightness");

    QTest::newRow("black") << 0 << 0.0f;
    QTest::newRow("mid grey") << 128 << 53.585f;
    QTest::newRow("white") << 255 << 100.0f;
}

void TestSlic::neutralColoursHaveNoChroma()
{
    QFETCH(int, grey);
    QFETCH(float, lightness);

    const LAB lab(grey, grey, grey);

    compareLab(lab.l, lightness, 0.1f, "l");
    compareLab(lab.a, 0.0f, 0.1f, "a");
    compareLab(lab.b, 0.0f, 0.1f, "b");
}

void TestSlic::primariesMatchReferenceLab_data()
{
    QTest::addColumn<int>("r");
    QTest::addColumn<int>("g");
    QTest::addColumn<int>("b");
    QTest::addColumn<float>("l");
    QTest::addColumn<float>("a");
    QTest::addColumn<float>("bStar");

    // Reference CIELAB values for the sRGB primaries under the D65 white
    // point, which is the matrix and normalisation setFromRGB implements.
    QTest::newRow("red") << 255 << 0 << 0 << 53.2408f << 80.0925f << 67.2032f;
    QTest::newRow("green") << 0 << 255 << 0 << 87.7347f << -86.1827f << 83.1793f;
    QTest::newRow("blue") << 0 << 0 << 255 << 32.2970f << 79.1875f << -107.8602f;
}

void TestSlic::primariesMatchReferenceLab()
{
    QFETCH(int, r);
    QFETCH(int, g);
    QFETCH(int, b);
    QFETCH(float, l);
    QFETCH(float, a);
    QFETCH(float, bStar);

    const LAB lab(r, g, b);

    compareLab(lab.l, l, 0.1f, "l");
    compareLab(lab.a, a, 0.1f, "a");
    compareLab(lab.b, bStar, 0.1f, "b");
}

// The flat layout is load-bearing: labels, pixels and every renderer index by
// y * width + x, so a transposed conversion would corrupt all of them.
void TestSlic::convertRGBtoLABIsRowMajor()
{
    QImage image = solidImage(4, 3, qRgb(0, 0, 0));
    image.setPixel(3, 2, qRgb(255, 0, 0));

    std::vector<LAB> pixels;
    convertRGBtoLAB(image, pixels);

    QCOMPARE(pixels.size(), size_t(12));

    // Red sits at the bottom-right corner, index 2 * 4 + 3.
    compareLab(pixels[2 * 4 + 3].l, 53.2408f, 0.1f, "l at (3,2)");
    compareLab(pixels[2 * 4 + 3].a, 80.0925f, 0.1f, "a at (3,2)");

    // The transposed index must not be the one carrying it.
    compareLab(pixels[3 * 4 + 2 - 4].l, 0.0f, 0.1f, "l at (2,2)");
    compareLab(pixels[0].l, 0.0f, 0.1f, "l at (0,0)");
}

void TestSlic::applyRejectsUnusableInput_data()
{
    QTest::addColumn<QImage>("image");
    QTest::addColumn<unsigned int>("spacing");
    QTest::addColumn<QString>("warning");

    QTest::newRow("null image") << QImage() << 10u << QString();
    QTest::newRow("zero spacing")
        << solidImage(16, 16, qRgb(10, 20, 30)) << 0u
        << QStringLiteral("SLIC: spacing of 0 would place no centers.");
    QTest::newRow("spacing larger than the image")
        << solidImage(8, 8, qRgb(10, 20, 30)) << 100u
        << QStringLiteral("SLIC: spacing is larger than the image; no centers placed.");
}

void TestSlic::applyRejectsUnusableInput()
{
    QFETCH(QImage, image);
    QFETCH(unsigned int, spacing);
    QFETCH(QString, warning);

    if (!warning.isEmpty()) {
        QTest::ignoreMessage(QtWarningMsg, qPrintable(warning));
    }

    SLIC slic(SLICConfig(1, spacing, 10.0, false));
    const SLICOutput output = slic.apply(image);

    QVERIFY(!output.isValide());
    QVERIFY(output.labels.empty());
}

void TestSlic::applyLabelsEveryPixelWithinTheCenterCount()
{
    QImage image = solidImage(40, 30, qRgb(90, 120, 150));

    // A little structure, so the clusters are not all identical.
    for (int y = 0; y < 30; y++) {
        for (int x = 0; x < 40; x++) {
            image.setPixel(x, y, qRgb((x * 6) % 256, (y * 8) % 256, 128));
        }
    }

    SLIC slic(SLICConfig(3, 10, 10.0, false));
    const SLICOutput output = slic.apply(image);

    QVERIFY(output.isValide());
    QCOMPARE(output.width, 40);
    QCOMPARE(output.height, 30);
    QCOMPARE(output.labels.size(), size_t(40 * 30));

    const int centers = centerGridCount(40, 10) * centerGridCount(30, 10);
    QCOMPARE(centers, 12);

    // Every pixel must belong to a real center: the 3x3 candidate block always
    // contains at least one, so -1 may not survive a run with iterations >= 1.
    for (int label : output.labels) {
        QVERIFY2(label >= 0 && label < centers,
                 qPrintable(QStringLiteral("label %1 out of range").arg(label)));
    }
}

// The assignment step is split across cores. If two threads could write the
// same label, or a chunk boundary dropped rows, repeated runs would diverge.
void TestSlic::applyIsDeterministic()
{
    QImage image(64, 64, QImage::Format_RGB32);

    for (int y = 0; y < 64; y++) {
        for (int x = 0; x < 64; x++) {
            image.setPixel(x, y, qRgb((x * 3 + y) % 256, (y * 5) % 256, (x ^ y) % 256));
        }
    }

    SLIC slic(SLICConfig(4, 8, 12.0, false));

    const SLICOutput first = slic.apply(image);
    const SLICOutput second = slic.apply(image);

    QVERIFY(first.isValide());
    QCOMPARE(first.labels, second.labels);
}

// Documents current behaviour rather than endorsing it: the k-means loop runs
// `iterations` times, so zero of them leaves the label buffer at its -1 fill
// while isValide() still reports true.
void TestSlic::applyWithoutIterationsAssignsNothing()
{
    SLIC slic(SLICConfig(0, 10, 10.0, false));
    const SLICOutput output = slic.apply(solidImage(32, 32, qRgb(40, 50, 60)));

    QVERIFY(output.isValide());
    QCOMPARE(output.labels.size(), size_t(32 * 32));

    for (int label : output.labels) {
        QCOMPARE(label, -1);
    }
}

// With the colour term dominating, a cluster must not straddle a hard colour
// edge: the labels found on either side of the seam have to be disjoint sets.
void TestSlic::applyKeepsTwoColourBlocksApart()
{
    QImage image(40, 20, QImage::Format_RGB32);

    for (int y = 0; y < 20; y++) {
        for (int x = 0; x < 40; x++) {
            image.setPixel(x, y, x < 20 ? qRgb(220, 20, 20) : qRgb(20, 20, 220));
        }
    }

    SLIC slic(SLICConfig(5, 10, 1.0, false));
    const SLICOutput output = slic.apply(image);

    QVERIFY(output.isValide());

    QSet<int> left;
    QSet<int> right;

    for (int y = 0; y < 20; y++) {
        for (int x = 0; x < 40; x++) {
            const int label = output.labels[static_cast<size_t>(y) * 40 + x];
            (x < 20 ? left : right).insert(label);
        }
    }

    QVERIFY(!left.isEmpty());
    QVERIFY(!right.isEmpty());
    QCOMPARE(left.intersects(right), false);
}

// The seam is detected by comparing 4-neighbours, and the loops deliberately
// skip the outermost row and column because those neighbours would be out of
// bounds. Both halves of that are pinned here.
void TestSlic::drawBoundariesMarksTheSeamAndNothingElse()
{
    const QRgb background = qRgb(10, 20, 30);
    const QRgb marker = qRgb(255, 0, 255);

    const QImage original = solidImage(8, 8, background);
    const QImage result = drawBoundaries(verticalSplit(8, 8), original, marker);

    QCOMPARE(result.size(), original.size());

    for (int y = 0; y < 8; y++) {
        for (int x = 0; x < 8; x++) {
            const bool interior = (y >= 1 && y <= 6) && (x >= 1 && x <= 6);
            const bool onSeam = (x == 3 || x == 4);
            const QRgb expected = (interior && onSeam) ? marker : background;

            QVERIFY2(result.pixel(x, y) == expected,
                     qPrintable(QStringLiteral("pixel (%1,%2)").arg(x).arg(y)));
        }
    }
}

void TestSlic::drawBoundariesLeavesTheOriginalAlone()
{
    const QRgb background = qRgb(10, 20, 30);
    QImage original = solidImage(8, 8, background);

    const QImage before = original.copy();
    const QImage result = drawBoundaries(verticalSplit(8, 8), original, qRgb(255, 0, 255));

    QCOMPARE(original, before);
    QVERIFY(result != before);
}

void TestSlic::drawBoundariesRejectsAMismatchedImage()
{
    QTest::ignoreMessage(QtWarningMsg, "drawBoundaries: labels do not match the image.");

    const QImage original = solidImage(4, 4, qRgb(1, 2, 3));
    const QImage result = drawBoundaries(verticalSplit(8, 8), original, qRgb(255, 0, 255));

    QCOMPARE(result, original);
}

void TestSlic::fillAverageColourAveragesPerLabel()
{
    QImage image(2, 2, QImage::Format_RGB32);
    image.setPixel(0, 0, qRgb(10, 20, 30));
    image.setPixel(1, 0, qRgb(30, 60, 90));
    image.setPixel(0, 1, qRgb(200, 100, 0));
    image.setPixel(1, 1, qRgb(100, 50, 2));

    // Row 0 is cluster 0, row 1 is cluster 1.
    SLICOutput output;
    output.width = 2;
    output.height = 2;
    output.labels = {0, 0, 1, 1};

    const QImage result = fillAverageColour(output, image);

    // Integer means, channel by channel, exactly as the implementation sums.
    QCOMPARE(result.pixel(0, 0), qRgb(20, 40, 60));
    QCOMPARE(result.pixel(1, 0), qRgb(20, 40, 60));
    QCOMPARE(result.pixel(0, 1), qRgb(150, 75, 1));
    QCOMPARE(result.pixel(1, 1), qRgb(150, 75, 1));
}

void TestSlic::fillAverageColourKeepsUnlabelledPixels()
{
    QImage image(2, 2, QImage::Format_RGB32);
    image.setPixel(0, 0, qRgb(10, 20, 30));
    image.setPixel(1, 0, qRgb(30, 60, 90));
    image.setPixel(0, 1, qRgb(77, 88, 99));
    image.setPixel(1, 1, qRgb(1, 2, 3));

    SLICOutput output;
    output.width = 2;
    output.height = 2;
    output.labels = {0, 0, -1, -1};

    const QImage result = fillAverageColour(output, image);

    QCOMPARE(result.pixel(0, 0), qRgb(20, 40, 60));
    QCOMPARE(result.pixel(1, 0), qRgb(20, 40, 60));

    // No center reached these, so they keep what they came in with.
    QCOMPARE(result.pixel(0, 1), qRgb(77, 88, 99));
    QCOMPARE(result.pixel(1, 1), qRgb(1, 2, 3));
}

void TestSlic::fillAverageColourLeavesTheOriginalAlone()
{
    QImage original(4, 2, QImage::Format_RGB32);

    for (int y = 0; y < 2; y++) {
        for (int x = 0; x < 4; x++) {
            original.setPixel(x, y, qRgb(x * 40, y * 80, 7));
        }
    }

    const QImage before = original.copy();
    const QImage result = fillAverageColour(verticalSplit(4, 2), original);

    QCOMPARE(original, before);
    QVERIFY(result != before);
}

void TestSlic::fillAverageColourRejectsAMismatchedImage()
{
    QTest::ignoreMessage(QtWarningMsg, "fillAverageColour: labels do not match the image.");

    const QImage original = solidImage(4, 4, qRgb(1, 2, 3));
    const QImage result = fillAverageColour(verticalSplit(8, 8), original);

    QCOMPARE(result, original);
}

// Regression guard for the copy-on-write detach race. Both renderers take
// bits() on the calling thread precisely so the worker threads cannot each
// trigger the detach and write into a buffer that is about to be discarded;
// the symptom was a band of untouched rows. The image here is tall enough to
// be split into many chunks and is deliberately shared, so convertToFormat
// returns a shallow copy and bits() really does have to detach.
void TestSlic::renderersWriteEveryRowOfASharedImage()
{
    const int width = 64;
    const int height = 512;

    QImage original(width, height, QImage::Format_RGB32);

    for (int y = 0; y < height; y++) {
        const QRgb colour = (y % 2 == 0) ? qRgb(0, 0, 0) : qRgb(200, 100, 50);
        QRgb* line = reinterpret_cast<QRgb*>(original.scanLine(y));

        for (int x = 0; x < width; x++) {
            line[x] = colour;
        }
    }

    // A second handle on the same buffer: now the refcount is above one and
    // the detach inside the renderer is unavoidable.
    const QImage shared = original;

    SLICOutput output;
    output.width = width;
    output.height = height;
    output.labels.assign(static_cast<size_t>(width) * height, 0);

    const QImage filled = fillAverageColour(output, shared);

    // Half the rows are black and half are (200,100,50), so the single
    // cluster's mean is (100,50,25) and no original row colour equals it.
    // An untouched band would therefore stand out.
    const QRgb mean = qRgb(100, 50, 25);

    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            QVERIFY2(filled.pixel(x, y) == mean,
                     qPrintable(QStringLiteral("fillAverageColour missed (%1,%2)")
                                    .arg(x).arg(y)));
        }
    }

    // Same exercise for the boundary pass: with one cluster everywhere there
    // is no seam, so a correct run must change nothing at all.
    const QImage traced = drawBoundaries(output, shared, qRgb(255, 0, 255));
    QCOMPARE(traced, shared);

    // And the shared source itself must have survived both.
    QCOMPARE(shared, original);
}

QTEST_GUILESS_MAIN(TestSlic)

#include "test_slic.moc"
