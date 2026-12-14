#include "network/CtvdFrameAssembler.h"

#include <QtTest>
#include <QtEndian>
#include <QBuffer>

namespace {
void put16(QByteArray &b, int o, quint16 v) { qToBigEndian<quint16>(v, reinterpret_cast<uchar *>(b.data() + o)); }
void put32(QByteArray &b, int o, quint32 v) { qToBigEndian<quint32>(v, reinterpret_cast<uchar *>(b.data() + o)); }
void put64(QByteArray &b, int o, quint64 v) { qToBigEndian<quint64>(v, reinterpret_cast<uchar *>(b.data() + o)); }
QByteArray packet(quint32 id, quint16 index, quint16 total, quint64 timestamp,
                  const QByteArray &payload)
{
    QByteArray d(32, '\0');
    d.replace(0, 4, QByteArrayLiteral("CTVD"));
    d[4] = 1; d[5] = 0;
    put16(d, 6, 32); put32(d, 8, id); put16(d, 12, index);
    put16(d, 14, total); put64(d, 16, timestamp);
    put16(d, 24, static_cast<quint16>(payload.size()));
    d.append(payload);
    return d;
}
QByteArray jpeg()
{
    QImage image(96, 72, QImage::Format_RGB32);
    for (int y = 0; y < image.height(); ++y)
        for (int x = 0; x < image.width(); ++x)
            image.setPixelColor(x, y, QColor((x * 37 + y * 11) % 256,
                                             (x * 13 + y * 29) % 256,
                                             (x * 7 + y * 53) % 256));
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "JPEG");
    return bytes;
}
}

class CtvdFrameAssemblerTests : public QObject
{
    Q_OBJECT
private slots:
    void parsesValidHeaderAndDecodesJpeg();
    void rejectsMalformedHeader_data();
    void rejectsMalformedHeader();
    void supportsOutOfOrderAndIgnoresDuplicates();
    void rejectsInconsistentMetadata();
    void rejectsOversizedFrames();
    void expiresIncompleteFrame();
    void rejectsJpegDecodeFailure();
};

void CtvdFrameAssemblerTests::parsesValidHeaderAndDecodesJpeg()
{
    CtvdFrameAssembler a;
    const QByteArray bytes = jpeg();
    std::optional<CtvdFrameAssembler::CompletedFrame> result;
    for (int i = 0; i < bytes.size(); i += 1200) {
        const QByteArray chunk = bytes.mid(i, 1200);
        result = a.addDatagram(packet(7, static_cast<quint16>(i / 1200),
                                      static_cast<quint16>((bytes.size() + 1199) / 1200),
                                      123456, chunk));
    }
    QVERIFY(result.has_value());
    QCOMPARE(result->frameId, quint32(7));
    QCOMPARE(result->timestampUnixMs, quint64(123456));
    QCOMPARE(result->jpeg, bytes);
    QCOMPARE(result->image.size(), QSize(96, 72));
}

void CtvdFrameAssemblerTests::rejectsMalformedHeader_data()
{
    QTest::addColumn<QString>("caseName");
    QTest::newRow("magic") << QStringLiteral("magic");
    QTest::newRow("version") << QStringLiteral("version");
    QTest::newRow("header length") << QStringLiteral("header");
    QTest::newRow("payload length") << QStringLiteral("payload");
    QTest::newRow("chunk index") << QStringLiteral("index");
    QTest::newRow("zero chunks") << QStringLiteral("zero");
}

void CtvdFrameAssemblerTests::rejectsMalformedHeader()
{
    QFETCH(QString, caseName);
    QByteArray d = packet(1, 0, 1, 99, QByteArrayLiteral("x"));
    if (caseName == "magic") d[0] = 'X';
    else if (caseName == "version") d[4] = 2;
    else if (caseName == "header") put16(d, 6, 31);
    else if (caseName == "payload") put16(d, 24, 2);
    else if (caseName == "index") put16(d, 12, 1);
    else if (caseName == "zero") put16(d, 14, 0);
    CtvdFrameAssembler a;
    QVERIFY(!a.addDatagram(d).has_value());
    QVERIFY(!a.lastError().isEmpty());
}

void CtvdFrameAssemblerTests::supportsOutOfOrderAndIgnoresDuplicates()
{
    CtvdFrameAssembler a;
    const QByteArray bytes = jpeg();
    QVERIFY(bytes.size() > 1200);
    const int total = (bytes.size() + 1199) / 1200;
    auto makeChunk = [&bytes, total](int index) {
        return packet(2, static_cast<quint16>(index), static_cast<quint16>(total), 200,
                      bytes.mid(index * 1200, 1200));
    };
    QCOMPARE(a.addDatagram(makeChunk(total - 1)).has_value(), false);
    QCOMPARE(a.addDatagram(makeChunk(total - 1)).has_value(), false);
    QCOMPARE(a.incompleteFrameCount(), 1);
    std::optional<CtvdFrameAssembler::CompletedFrame> result;
    for (int i = total - 2; i >= 0; --i) result = a.addDatagram(makeChunk(i));
    QVERIFY(result.has_value());
    QCOMPARE(result->jpeg, bytes);
    QCOMPARE(result->image.size(), QSize(96, 72));
    QCOMPARE(a.bufferedBytes(), qsizetype(0));
}

void CtvdFrameAssemblerTests::rejectsInconsistentMetadata()
{
    CtvdFrameAssembler a;
    QVERIFY(!a.addDatagram(packet(3, 0, 2, 300, QByteArray(1200, 'a'))));
    QVERIFY(!a.addDatagram(packet(3, 1, 2, 301, QByteArray(20, 'b'))));
    QVERIFY(a.lastError().contains("metadata"));
    QCOMPARE(a.incompleteFrameCount(), 0);
}

void CtvdFrameAssemblerTests::rejectsOversizedFrames()
{
    CtvdFrameAssembler::Limits limits;
    limits.maximumFrameBytes = 1500;
    CtvdFrameAssembler a(limits);
    QVERIFY(!a.addDatagram(packet(4, 0, 2, 400, QByteArray(1200, 'a'))));
    QVERIFY(!a.addDatagram(packet(4, 1, 2, 400, QByteArray(400, 'b'))));
    QVERIFY(a.lastError().contains("size"));
    QCOMPARE(a.bufferedBytes(), qsizetype(0));
}

void CtvdFrameAssemblerTests::expiresIncompleteFrame()
{
    CtvdFrameAssembler::Limits limits;
    limits.incompleteTimeout = std::chrono::milliseconds(10);
    CtvdFrameAssembler a(limits);
    const auto start = CtvdFrameAssembler::Clock::now();
    QVERIFY(!a.addDatagram(packet(5, 0, 2, 500, QByteArray(1200, 'a')), start));
    QCOMPARE(a.incompleteFrameCount(), 1);
    a.expire(start + std::chrono::milliseconds(11));
    QCOMPARE(a.incompleteFrameCount(), 0);
    QCOMPARE(a.bufferedBytes(), qsizetype(0));
}

void CtvdFrameAssemblerTests::rejectsJpegDecodeFailure()
{
    CtvdFrameAssembler a;
    QVERIFY(!a.addDatagram(packet(6, 0, 1, 600, QByteArrayLiteral("not a jpeg"))));
    QVERIFY(a.lastError().contains("valid JPEG"));
}

QTEST_GUILESS_MAIN(CtvdFrameAssemblerTests)
#include "CtvdFrameAssemblerTests.moc"
