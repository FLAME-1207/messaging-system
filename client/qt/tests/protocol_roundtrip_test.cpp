#include "gateway.qpb.h"
#include "user.qpb.h"

#include <QProtobufSerializer>
#include <QTest>

class ProtocolRoundtripTest final : public QObject {
    Q_OBJECT

private slots:
    void loginProtocolRoundTrips();
    void authenticationProtocolRoundTrips();
    void profileProtocolRoundTrips();
    void truncatedPayloadIsRejected();
};

void ProtocolRoundtripTest::loginProtocolRoundTrips() {
    bite_im::UserLoginRsp source;
    source.setRequestId(QStringLiteral("login-request"));
    source.setSuccess(true);
    source.setLoginSessionId(QStringLiteral("session-id"));

    QProtobufSerializer serializer;
    const QByteArray bytes = source.serialize(&serializer);
    bite_im::UserLoginRsp decoded;

    QVERIFY(decoded.deserialize(&serializer, bytes));
    QCOMPARE(decoded.requestId(), source.requestId());
    QCOMPARE(decoded.success(), source.success());
    QCOMPARE(decoded.loginSessionId(), source.loginSessionId());
} // loginProtocolRoundTrips：验证用户名登录响应能够通过 Qt Protobuf 无损往返

void ProtocolRoundtripTest::authenticationProtocolRoundTrips() {
    bite_im::ClientAuthenticationReq source;
    source.setRequestId(QStringLiteral("auth-request"));
    source.setSessionId(QStringLiteral("session-id"));

    QProtobufSerializer serializer;
    const QByteArray bytes = source.serialize(&serializer);
    bite_im::ClientAuthenticationReq decoded;

    QVERIFY(decoded.deserialize(&serializer, bytes));
    QCOMPARE(decoded.requestId(), source.requestId());
    QCOMPARE(decoded.sessionId(), source.sessionId());
} // authenticationProtocolRoundTrips：验证 WebSocket 首帧鉴权请求保持字段和值

void ProtocolRoundtripTest::profileProtocolRoundTrips() {
    bite_im::GetUserInfoReq source;
    source.setRequestId(QStringLiteral("profile-request"));
    source.setSessionId(QStringLiteral("session-id"));

    QProtobufSerializer serializer;
    const QByteArray bytes = source.serialize(&serializer);
    bite_im::GetUserInfoReq decoded;

    QVERIFY(decoded.deserialize(&serializer, bytes));
    QCOMPARE(decoded.requestId(), source.requestId());
    QVERIFY(decoded.hasSessionId());
    QCOMPARE(decoded.sessionId(), source.sessionId());
} // profileProtocolRoundTrips：验证个人资料请求的 optional Session 字段能够无损往返

void ProtocolRoundtripTest::truncatedPayloadIsRejected() {
    bite_im::UserLoginRsp source;
    source.setRequestId(QString(180, QLatin1Char('x')));
    source.setSuccess(true);
    source.setLoginSessionId(QStringLiteral("session-id"));

    QProtobufSerializer serializer;
    QByteArray bytes = source.serialize(&serializer);
    QVERIFY(bytes.size() > 2);
    bytes.chop(1);

    bite_im::UserLoginRsp decoded;
    QVERIFY(!decoded.deserialize(&serializer, bytes));
} // truncatedPayloadIsRejected：验证截断的登录响应不会被误当作完整协议消息

QTEST_APPLESS_MAIN(ProtocolRoundtripTest)

#include "protocol_roundtrip_test.moc"
