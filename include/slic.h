#ifndef SLIC_H
#define SLIC_H

#include <vector>
#include <QImage>
#include <QPoint>
#include <QDebug>

struct SLICConfig {
    SLICConfig() : showBoundaries(false),
        fillAverage(false),
        compactness(0),
        iterations(0),
        spacing(0) {};

    SLICConfig(unsigned int __iterations, unsigned int __spacing, double __compactness,
               bool __showBoundaries, bool __fillAverage = false)
        : showBoundaries(__showBoundaries), fillAverage(__fillAverage), compactness(__compactness),
        iterations(__iterations), spacing(__spacing) {};

    bool showBoundaries;
    bool fillAverage;
    double compactness;
    unsigned int iterations;
    unsigned int spacing;
};

// Float rather than int: the components are small (a and b sit roughly in
// -128..127, l in 0..100) and truncating them to whole numbers threw away
// most of the colour detail the distance function is supposed to weigh.
struct LAB {
    LAB(int __r, int __g, int __b) { setFromRGB(__r, __g, __b); }
    LAB() : l(0), a(0), b(0) {}

    void setFromRGB(int __r, int __g, int __b);

    float l, a, b;
};

struct Center {
    Center() : position(QPoint(0, 0)), colour(LAB()) {}
    Center(QPoint __position, LAB __colour) : position(__position), colour(__colour) {}

    QPoint position;
    LAB colour;
};

struct SLICOutput {
    std::vector<int> labels;
    int height, width;

    bool isValide() const { return !labels.empty(); }
};

class SLIC {
public:
    SLIC();
    SLIC(const SLICConfig& __config) : config(__config) {};
    ~SLIC();

    void setConfig(SLICConfig __config);
    SLICConfig getConfig() const;

    SLICOutput apply(const QImage& image);

private:
    std::vector<Center> initializeCenters(const std::vector<LAB>& pixels, int width, int height);
    std::vector<int> kMeans(const std::vector<LAB>& pixels, int width, int height,
                            std::vector<Center>& centers, unsigned int iterations = 1);

    SLICConfig config;
};

QImage drawBoundaries(const SLICOutput& output, const QImage& original, QRgb colour);

// Flattens every superpixel to the mean colour of the pixels it covers. Both
// this and drawBoundaries return a new image and leave the original alone, so
// the two compose: fill first, then trace the boundaries over the result.
QImage fillAverageColour(const SLICOutput& output, const QImage& original);

// Pixels are stored flat, indexed y * width + x, to match SLICOutput::labels
// and to keep a row contiguous in memory.
void convertRGBtoLAB(const QImage& image, std::vector<LAB>& output);

// Number of cluster centers along one axis, given the seeding grid. Exposed
// because the assignment step maps a pixel back to its candidate centers
// through this same arithmetic.
int centerGridCount(int extent, int spacing);

#endif // SLIC_H
