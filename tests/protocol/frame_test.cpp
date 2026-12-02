// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "proto/frame.h"

#include <QByteArray>
#include <QFile>
#include <QString>
#include <QTest>

using namespace Qqk::Proto;

class FrameTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void encodesJsonFrame();
    void roundTripsJsonPayload();
    void rejectsZeroLength();
    void rejectsOversizedLength();
    void reportsTruncatedFrames();
    void rejectsUnknownType();
    void decodesMultipleFrames();
    void matchesGoldenHelloFixture();
};

void FrameTest::encodesJsonFrame()
{
    const auto frame = encode(FrameType::Json, QByteArrayLiteral("{}"));
    QVERIFY(frame.has_value());

    const QByteArray expected = QByteArray::fromHex("00000003017b7d");
    QCOMPARE(*frame, expected);
}

void FrameTest::roundTripsJsonPayload()
{
    const QByteArray payload = QByteArrayLiteral(R"({"id":1,"op":"version"})");
    const auto encoded = encode(FrameType::Json, payload);
    QVERIFY(encoded.has_value());

    const DecodeResult decoded = decode(*encoded);
    QVERIFY(decoded.error == DecodeError::None);
    QVERIFY(decoded.frame.has_value());
    QVERIFY(decoded.frame->type == FrameType::Json);
    QCOMPARE(decoded.frame->payload, payload);
    QCOMPARE(decoded.consumed, encoded->size());
}

void FrameTest::rejectsZeroLength()
{
    const DecodeResult decoded = decode(QByteArray::fromHex("00000000"));
    QVERIFY(decoded.error == DecodeError::LengthTooSmall);
    QVERIFY(!decoded.frame.has_value());
}

void FrameTest::rejectsOversizedLength()
{
    const DecodeResult decoded = decode(QByteArray::fromHex("01000001"));
    QVERIFY(decoded.error == DecodeError::LengthTooLarge);
    QVERIFY(!decoded.frame.has_value());
}

void FrameTest::reportsTruncatedFrames()
{
    const DecodeResult noHeader = decode(QByteArray::fromHex("000000"));
    QVERIFY(noHeader.error == DecodeError::NeedMoreData);

    const DecodeResult noPayload = decode(QByteArray::fromHex("00000005017b"));
    QVERIFY(noPayload.error == DecodeError::NeedMoreData);
    QVERIFY(!noPayload.frame.has_value());
}

void FrameTest::rejectsUnknownType()
{
    const DecodeResult decoded = decode(QByteArray::fromHex("00000002ff00"));
    QVERIFY(decoded.error == DecodeError::UnknownType);
    QVERIFY(!decoded.frame.has_value());
}

void FrameTest::decodesMultipleFrames()
{
    const auto first = encode(FrameType::Json, QByteArrayLiteral("a"));
    const auto second = encode(FrameType::Data, QByteArrayLiteral("bc"));
    QVERIFY(first.has_value());
    QVERIFY(second.has_value());

    QByteArray buffer = *first;
    buffer.append(*second);

    const DecodeResult firstResult = decode(buffer);
    QVERIFY(firstResult.error == DecodeError::None);
    QVERIFY(firstResult.frame.has_value());
    QCOMPARE(firstResult.frame->payload, QByteArrayLiteral("a"));
    QCOMPARE(firstResult.consumed, first->size());

    const DecodeResult secondResult = decode(QByteArrayView(buffer).sliced(firstResult.consumed));
    QVERIFY(secondResult.error == DecodeError::None);
    QVERIFY(secondResult.frame.has_value());
    QVERIFY(secondResult.frame->type == FrameType::Data);
    QCOMPARE(secondResult.frame->payload, QByteArrayLiteral("bc"));
}

void FrameTest::matchesGoldenHelloFixture()
{
    QFile fixture(QStringLiteral(QQK_GOLDEN_DIR "/hello_frame.hex"));
    QVERIFY2(fixture.open(QIODevice::ReadOnly), qPrintable(fixture.errorString()));

    const QByteArray expected = QByteArray::fromHex(fixture.readAll().trimmed());
    const QByteArray payload = QByteArrayLiteral(R"({"id":1,"op":"hello","params":{"proto":{"major":1,"minor":0}}})");
    const auto encoded = encode(FrameType::Json, payload);
    QVERIFY(encoded.has_value());
    QCOMPARE(*encoded, expected);

    const DecodeResult decoded = decode(expected);
    QVERIFY(decoded.error == DecodeError::None);
    QVERIFY(decoded.frame.has_value());
    QVERIFY(decoded.frame->type == FrameType::Json);
    QCOMPARE(decoded.frame->payload, payload);
}

QTEST_GUILESS_MAIN(FrameTest)

#include "frame_test.moc"
