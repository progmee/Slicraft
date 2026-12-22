#include "slic.h"

#include <QThread>
#include <QtConcurrent>

#include <algorithm>
#include <cmath>
#include <limits>

namespace {

// sRGB -> linear is the same curve for all three channels and there are only
// 256 possible inputs, so the three pow() calls per pixel collapse into three
// table lookups.
struct SrgbTable {
    SrgbTable() {
        for (int i = 0; i < 256; i++) {
            const double c = i / 255.0;
            value[i] = (c > 0.04045) ? std::pow((c + 0.055) / 1.055, 2.4) : c / 12.92;
        }
    }

    double value[256];
};

const SrgbTable srgbToLinear;

inline double pivot(double t) {
    return t > 0.008856 ? std::cbrt(t) : (7.787 * t + 16.0 / 116.0);
}

// Splits [begin, end) into a few more chunks than there are cores and runs
// them on the global pool. More chunks than cores keeps the pool busy when
// rows cost different amounts; one task per row would drown in overhead.
template <typename Body>
void parallelFor(int begin, int end, Body&& body) {
    const int count = end - begin;

    if (count <= 0) {
        return;
    }

    const int chunks = std::clamp(QThread::idealThreadCount() * 4, 1, count);
    const int size = (count + chunks - 1) / chunks;

    QList<int> starts;
    starts.reserve(chunks);

    for (int start = begin; start < end; start += size) {
        starts.append(start);
    }

    if (starts.size() == 1) {
        body(begin, end);
        return;
    }

    QtConcurrent::blockingMap(starts, [&](int start) {
        body(start, std::min(start + size, end));
    });
}

} // namespace

void LAB::setFromRGB(int __r, int __g, int __b) {
    const double norm_r = srgbToLinear.value[__r];
    const double norm_g = srgbToLinear.value[__g];
    const double norm_b = srgbToLinear.value[__b];

    const double x = (0.4124*norm_r + 0.3576*norm_g + 0.1805*norm_b) / 0.95047;
    const double y = (0.2126*norm_r + 0.7152*norm_g + 0.0722*norm_b) / 1.00000;
    const double z = (0.0193*norm_r + 0.1192*norm_g + 0.9505*norm_b) / 1.08883;

    const double fx = pivot(x);
    const double fy = pivot(y);
    const double fz = pivot(z);

    l = static_cast<float>(116 * fy - 16);
    a = static_cast<float>(500 * (fx - fy));
    b = static_cast<float>(200 * (fy - fz));
}

int centerGridCount(int extent, int spacing) {
    if (spacing <= 0) {
        return 0;
    }

    // Centers sit at spacing/2, spacing/2 + spacing, ... while below extent.
    const int start = spacing / 2;

    if (start >= extent) {
        return 0;
    }

    return (extent - start + spacing - 1) / spacing;
}

void convertRGBtoLAB(const QImage& image, std::vector<LAB>& output) {
    // One conversion up front beats QImage::pixel(), which re-derives the
    // format for every single pixel. Already-RGB32 images are not copied.
    const QImage source = image.convertToFormat(QImage::Format_RGB32);

    const int width = source.width();
    const int height = source.height();

    output.resize(static_cast<size_t>(width) * height);

    parallelFor(0, height, [&](int from, int to) {
        for (int y = from; y < to; y++) {
            const QRgb* line = reinterpret_cast<const QRgb*>(source.constScanLine(y));
            LAB* target = output.data() + static_cast<size_t>(y) * width;

            for (int x = 0; x < width; x++) {
                const QRgb rgb = line[x];

                target[x].setFromRGB(qRed(rgb), qGreen(rgb), qBlue(rgb));
            }
        }
    });
}

std::vector<Center> SLIC::initializeCenters(const std::vector<LAB>& pixels, int width, int height) {
    const int spacing = static_cast<int>(config.spacing);

    const int cols = centerGridCount(width, spacing);
    const int rows = centerGridCount(height, spacing);

    // Initialize centers
    std::vector<Center> centers;
    centers.reserve(static_cast<size_t>(cols) * rows);

    for (int row = 0; row < rows; row++) {
        const int y = spacing / 2 + row * spacing;

        for (int col = 0; col < cols; col++) {
            const int x = spacing / 2 + col * spacing;

            centers.emplace_back(QPoint(x, y), pixels[static_cast<size_t>(y) * width + x]);
        }
    }

    return centers;
}

QImage drawBoundaries(const SLICOutput& output, const QImage& original, QRgb colour) {
    const int width = output.width;
    const int height = output.height;

    if (!output.isValide() || original.width() != width || original.height() != height) {
        qWarning() << "drawBoundaries: labels do not match the image.";
        return original;
    }

    QImage result = original.convertToFormat(QImage::Format_RGB32);

    // bits() detaches a shared buffer; calling scanLine() from the worker
    // threads instead would have each of them race on that detach, and the
    // rows written before it completes land in the buffer being discarded.
    uchar* base = result.bits();
    const qsizetype stride = result.bytesPerLine();

    const int* labels = output.labels.data();

    parallelFor(1, height - 1, [&](int from, int to) {
        for (int y = from; y < to; y++) {
            const int* row = labels + static_cast<size_t>(y) * width;
            QRgb* target = reinterpret_cast<QRgb*>(base + y * stride);

            for (int x = 1; x < width - 1; x++) {
                const int superPixel = row[x];

                // Check each side inside of 1D vector
                if (row[x + 1] != superPixel || row[x - 1] != superPixel
                    || row[x + width] != superPixel || row[x - width] != superPixel) {
                    target[x] = colour;
                }
            }
        }
    });

    return result;
}

QImage fillAverageColour(const SLICOutput& output, const QImage& original) {
    const int width = output.width;
    const int height = output.height;

    if (!output.isValide() || original.width() != width || original.height() != height) {
        qWarning() << "fillAverageColour: labels do not match the image.";
        return original;
    }

    // Labels are center indices, so the count is the largest one seen plus
    // one; kMeans can leave a center with no pixels at all.
    int clusters = 0;

    for (int label : output.labels) {
        clusters = std::max(clusters, label + 1);
    }

    if (clusters == 0) {
        return original;
    }

    QImage result = original.convertToFormat(QImage::Format_RGB32);

    // Detached once here, for the same reason as in drawBoundaries: scanLine()
    // from several threads at once races on the copy-on-write detach.
    uchar* base = result.bits();
    const qsizetype stride = result.bytesPerLine();

    // Channel sums stay in 64-bit integers: a single cluster can cover the
    // whole image, and 255 * 2^32 pixels still fits.
    std::vector<qint64> sumRed(clusters, 0);
    std::vector<qint64> sumGreen(clusters, 0);
    std::vector<qint64> sumBlue(clusters, 0);
    std::vector<qint64> count(clusters, 0);

    const int* labels = output.labels.data();

    for (int y = 0; y < height; y++) {
        const int* row = labels + static_cast<size_t>(y) * width;
        const QRgb* line = reinterpret_cast<const QRgb*>(base + y * stride);

        for (int x = 0; x < width; x++) {
            const int label = row[x];

            // A pixel no center reached keeps its original colour.
            if (label < 0) {
                continue;
            }

            const QRgb rgb = line[x];

            sumRed[label] += qRed(rgb);
            sumGreen[label] += qGreen(rgb);
            sumBlue[label] += qBlue(rgb);

            count[label]++;
        }
    }

    // Averaged once per cluster rather than once per pixel.
    std::vector<QRgb> mean(clusters, 0);

    for (int i = 0; i < clusters; i++) {
        if (count[i] > 0) {
            mean[i] = qRgb(static_cast<int>(sumRed[i] / count[i]),
                           static_cast<int>(sumGreen[i] / count[i]),
                           static_cast<int>(sumBlue[i] / count[i]));
        }
    }

    parallelFor(0, height, [&](int from, int to) {
        for (int y = from; y < to; y++) {
            const int* row = labels + static_cast<size_t>(y) * width;
            QRgb* target = reinterpret_cast<QRgb*>(base + y * stride);

            for (int x = 0; x < width; x++) {
                const int label = row[x];

                if (label >= 0 && count[label] > 0) {
                    target[x] = mean[label];
                }
            }
        }
    });

    return result;
}

SLIC::SLIC() {};
SLIC::~SLIC() {};

void SLIC::setConfig(SLICConfig __config) {
    config = __config;
}

SLICConfig SLIC::getConfig() const {
    return config;
}

SLICOutput SLIC::apply(const QImage& image) {
    // Avoid null image
    if (image.isNull()) {
        return SLICOutput();
    }

    if (config.spacing == 0) {
        qWarning() << "SLIC: spacing of 0 would place no centers.";
        return SLICOutput();
    }

    // The k-means loop runs `iterations` times, so zero of them would leave
    // every label at its initial -1 while isValide() still reported true --
    // a result that passes every check downstream and segments nothing.
    if (config.iterations == 0) {
        qWarning() << "SLIC: zero iterations would leave every pixel unassigned.";
        return SLICOutput();
    }

    const int width = image.width();
    const int height = image.height();

    // Save pixels in LAB format
    std::vector<LAB> pixels;

    convertRGBtoLAB(image, pixels); // Convert image to pixels in LAB format

    // Initialize centers
    std::vector<Center> centers = initializeCenters(pixels, width, height);

    if (centers.empty()) {
        qWarning() << "SLIC: spacing is larger than the image; no centers placed.";
        return SLICOutput();
    }

    SLICOutput output;

    // Fill output data
    output.labels = kMeans(pixels, width, height, centers, config.iterations); // Group clusters with kMeans method
    output.height = height; output.width = width;

    return output;
}

std::vector<int> SLIC::kMeans(const std::vector<LAB>& pixels, int width, int height,
                              std::vector<Center>& centers, unsigned int iterations)
{
    const int spacing = static_cast<int>(config.spacing);
    const int cols = centerGridCount(width, spacing);
    const int count = static_cast<int>(centers.size());

    std::vector<int> labels(static_cast<size_t>(width) * height, -1);

    // Structure of arrays: the assignment loop touches four center fields per
    // candidate, and reading them out of a vector<Center> drags QPoint and
    // padding through the cache for nothing.
    std::vector<float> centerX(count), centerY(count);
    std::vector<float> centerL(count), centerA(count), centerB(count);

    for (int i = 0; i < count; i++) {
        centerX[i] = centers[i].position.x();
        centerY[i] = centers[i].position.y();
        centerL[i] = centers[i].colour.l;
        centerA[i] = centers[i].colour.a;
        centerB[i] = centers[i].colour.b;
    }

    // Constant for the whole run, where distance() used to recompute it for
    // every pixel-center pair.
    const float ratio = static_cast<float>((config.compactness / config.spacing)
                                           * (config.compactness / config.spacing));

    std::vector<double> sumX(count), sumY(count), sumL(count), sumA(count), sumB(count);
    std::vector<qint64> members(count);

    for (unsigned int iteration = 0; iteration < iterations; iteration++) {

        // Assignment runs per pixel rather than per center. Center-major
        // writes race whenever two search windows overlap, which is most of
        // the image; pixel-major writes each label exactly once, so the rows
        // split across cores safely. A pixel only ever competes for the 3x3
        // block of centers around its own grid cell -- centers drift by less
        // than one spacing, so a nearer one cannot be outside it.
        parallelFor(0, height, [&](int from, int to) {
            for (int y = from; y < to; y++) {
                const int gridRow = (y - spacing / 2) / spacing;

                const LAB* pixelRow = pixels.data() + static_cast<size_t>(y) * width;
                int* labelRow = labels.data() + static_cast<size_t>(y) * width;

                for (int x = 0; x < width; x++) {
                    const int gridCol = (x - spacing / 2) / spacing;

                    const LAB& pixel = pixelRow[x];

                    float best = std::numeric_limits<float>::infinity();
                    int bestLabel = -1;

                    for (int row = gridRow - 1; row <= gridRow + 1; row++) {
                        if (row < 0) continue;

                        const int base = row * cols;
                        if (base >= count) break;

                        for (int col = gridCol - 1; col <= gridCol + 1; col++) {
                            if (col < 0 || col >= cols) continue;

                            const int index = base + col;
                            if (index >= count) continue;

                            const float dl = centerL[index] - pixel.l;
                            const float da = centerA[index] - pixel.a;
                            const float db = centerB[index] - pixel.b;

                            const float dx = centerX[index] - x;
                            const float dy = centerY[index] - y;

                            // Squared throughout: sqrt is monotonic, so it
                            // cannot change which center wins.
                            const float d = (dl * dl + da * da + db * db)
                                            + ratio * (dx * dx + dy * dy);

                            if (d < best) {
                                best = d;
                                bestLabel = index;
                            }
                        }
                    }

                    labelRow[x] = bestLabel;
                }
            }
        });

        // The previous version computed these averages and then dropped them
        // on the floor: centers never moved, so every iteration past the
        // first repeated identical work.
        std::fill(sumX.begin(), sumX.end(), 0.0);
        std::fill(sumY.begin(), sumY.end(), 0.0);
        std::fill(sumL.begin(), sumL.end(), 0.0);
        std::fill(sumA.begin(), sumA.end(), 0.0);
        std::fill(sumB.begin(), sumB.end(), 0.0);
        std::fill(members.begin(), members.end(), 0);

        for (int y = 0; y < height; y++) {
            const LAB* pixelRow = pixels.data() + static_cast<size_t>(y) * width;
            const int* labelRow = labels.data() + static_cast<size_t>(y) * width;

            for (int x = 0; x < width; x++) {
                const int label = labelRow[x];

                if (label < 0) {
                    continue;
                }

                sumX[label] += x;
                sumY[label] += y;
                sumL[label] += pixelRow[x].l;
                sumA[label] += pixelRow[x].a;
                sumB[label] += pixelRow[x].b;

                members[label]++;
            }
        }

        for (int i = 0; i < count; i++) {
            if (members[i] == 0) {
                continue;
            }

            centerX[i] = static_cast<float>(sumX[i] / members[i]);
            centerY[i] = static_cast<float>(sumY[i] / members[i]);
            centerL[i] = static_cast<float>(sumL[i] / members[i]);
            centerA[i] = static_cast<float>(sumA[i] / members[i]);
            centerB[i] = static_cast<float>(sumB[i] / members[i]);
        }
    }

    for (int i = 0; i < count; i++) {
        centers[i].position = QPoint(static_cast<int>(centerX[i]), static_cast<int>(centerY[i]));
        centers[i].colour.l = centerL[i];
        centers[i].colour.a = centerA[i];
        centers[i].colour.b = centerB[i];
    }

    return labels;
}
