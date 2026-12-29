// SPDX-License-Identifier: BSD-2-Clause
#include <QApplication>
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMainWindow>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

#include <mosquitto.h>

#include <cstdlib>
#include <cstring>
#include <iostream>

namespace {

constexpr char kWeatherTopic[] = "home/panel/weather";
constexpr char kStatusTopic[] = "home/panel/status";
constexpr char kRefreshTopic[] = "home/panel/command/refresh";

class MqttClient : public QObject {
	Q_OBJECT
public:
	MqttClient(const char *host, int port) : host_(host), port_(port) {}
	~MqttClient() { stop(); }

	void start()
	{
		client_ = mosquitto_new(nullptr, true, this);
		if (!client_) {
			retry();
			return;
		}
		mosquitto_connect_callback_set(client_, [](mosquitto *client, void *p, int rc) {
			if (rc == 0) {
				mosquitto_subscribe(client, nullptr, kWeatherTopic, 1);
				mosquitto_subscribe(client, nullptr, kStatusTopic, 1);
			}
			emit static_cast<MqttClient *>(p)->connectionChanged(rc == 0);
		});
		mosquitto_disconnect_callback_set(client_, [](mosquitto *, void *p, int) {
			emit static_cast<MqttClient *>(p)->connectionChanged(false);
		});
		mosquitto_publish_callback_set(client_, [](mosquitto *, void *p, int) {
			emit static_cast<MqttClient *>(p)->published();
		});
		mosquitto_message_callback_set(client_, [](mosquitto *, void *p, const mosquitto_message *msg) {
			if (msg->payload && msg->payloadlen > 0 && msg->payloadlen <= 4096)
				emit static_cast<MqttClient *>(p)->received(
				    QString::fromUtf8(msg->topic),
				    QString::fromUtf8(static_cast<const char *>(msg->payload), msg->payloadlen));
		});
		mosquitto_reconnect_delay_set(client_, 1, 15, true);
		int rc = mosquitto_connect_async(client_, host_, port_, 30);
		if (rc == MOSQ_ERR_SUCCESS)
			rc = mosquitto_loop_start(client_);
		if (rc != MOSQ_ERR_SUCCESS) {
			std::cerr << "MQTT startup: " << mosquitto_strerror(rc) << '\n';
			mosquitto_destroy(client_);
			client_ = nullptr;
			retry();
		}
	}

	void requestRefresh()
	{
		static constexpr char payload[] = "weather";
		if (client_)
			mosquitto_publish(client_, nullptr, kRefreshTopic,
			    static_cast<int>(sizeof(payload) - 1), payload, 1, false);
	}

signals:
	void connectionChanged(bool);
	void received(QString, QString);
	void published();

private:
	void retry()
	{
		emit connectionChanged(false);
		QTimer::singleShot(1500, this, &MqttClient::start);
	}
	void stop()
	{
		if (client_) {
			mosquitto_disconnect(client_);
			mosquitto_loop_stop(client_, false);
			mosquitto_destroy(client_);
		}
	}
	const char *host_;
	int port_;
	mosquitto *client_ = nullptr;
};

class Panel final : public QMainWindow {
	Q_OBJECT
public:
	Panel()
	{
		setObjectName(QStringLiteral("ember-panel"));
		setWindowTitle(QStringLiteral("Ember Panel"));
		setStyleSheet(QStringLiteral(
		    "QMainWindow { background: #101820; color: #f2f4f8; }"
		    "QLabel { color: #f2f4f8; } QPushButton { padding: 14px; font-size: 20px; }"));
		auto *body = new QWidget(this);
		auto *layout = new QVBoxLayout(body);
		layout->setContentsMargins(40, 32, 40, 32);
		layout->setSpacing(20);
		clock_ = new QLabel(body);
		clock_->setObjectName(QStringLiteral("panel-clock"));
		clock_->setAlignment(Qt::AlignCenter);
		clock_->setStyleSheet(QStringLiteral("font-size: 72px; font-weight: 600;"));
		weather_ = new QLabel(QStringLiteral("Weather: waiting for MQTT"), body);
		weather_->setTextFormat(Qt::PlainText);
		weather_->setObjectName(QStringLiteral("panel-weather"));
		weather_->setAlignment(Qt::AlignCenter);
		weather_->setStyleSheet(QStringLiteral("font-size: 30px;"));
		status_ = new QLabel(QStringLiteral("Home: waiting for MQTT"), body);
		status_->setTextFormat(Qt::PlainText);
		status_->setObjectName(QStringLiteral("panel-status"));
		status_->setAlignment(Qt::AlignCenter);
		status_->setStyleSheet(QStringLiteral("font-size: 26px;"));
		connection_ = new QLabel(QStringLiteral("MQTT: disconnected"), body);
		connection_->setObjectName(QStringLiteral("panel-connection"));
		connection_->setAlignment(Qt::AlignCenter);
		refresh_ = new QPushButton(QStringLiteral("Request update"), body);
		refresh_->setObjectName(QStringLiteral("panel-refresh"));
		layout->addStretch();
		layout->addWidget(clock_);
		layout->addWidget(weather_);
		layout->addWidget(status_);
		layout->addWidget(connection_);
		layout->addWidget(refresh_);
		layout->addStretch();
		setCentralWidget(body);
		connect(refresh_, &QPushButton::clicked, this, [this]() {
			if (mqtt_)
				mqtt_->requestRefresh();
		});
		auto *tick = new QTimer(this);
		connect(tick, &QTimer::timeout, this, &Panel::updateClock);
		tick->start(1000);
		updateClock();
	}

	void setMqtt(MqttClient *client) { mqtt_ = client; }

public slots:
	void applyMqttPayload(const QString &topic, const QString &payload)
	{
		const QJsonDocument doc = QJsonDocument::fromJson(payload.toUtf8());
		if (!doc.isObject())
			return;
		const QJsonObject obj = doc.object();
		if (topic == QLatin1String(kWeatherTopic)) {
			if (!obj.value(QStringLiteral("temperature_c")).isDouble() ||
			    !obj.value(QStringLiteral("summary")).isString())
				return;
			weather_->setText(QStringLiteral("%1 °C  ·  %2")
			    .arg(obj.value(QStringLiteral("temperature_c")).toDouble(), 0, 'f', 1)
			    .arg(obj.value(QStringLiteral("summary")).toString()));
		} else if (topic == QLatin1String(kStatusTopic)) {
			if (!obj.value(QStringLiteral("message")).isString())
				return;
			status_->setText(obj.value(QStringLiteral("message")).toString());
		}
		emit updated();
		connection_->setText(QStringLiteral("MQTT: connected · updated %1")
		    .arg(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"))));
	}

	void setConnectionState(bool connected)
	{
		if (!connected)
			connection_->setText(QStringLiteral("MQTT: offline · showing last values"));
		else
			connection_->setText(QStringLiteral("MQTT: connected"));
	}

signals:
	void updated();

private slots:
	void updateClock()
	{
		clock_->setText(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm")));
	}

private:
	QLabel *clock_ = nullptr;
	QLabel *weather_ = nullptr;
	QLabel *status_ = nullptr;
	QLabel *connection_ = nullptr;
	QPushButton *refresh_ = nullptr;
	MqttClient *mqtt_ = nullptr;
};


} // namespace

int main(int argc, char **argv)
{
	if (argc == 2 && std::strcmp(argv[1], "--version") == 0) {
		std::cout << "ember-panel " << EMBER_PANEL_VERSION << '\n';
		return 0;
	}
	QApplication app(argc, argv);
	const bool probe = argc == 2 && std::strcmp(argv[1], "--mqtt-smoke") == 0;
	const QByteArray host = qgetenv("EMBER_PANEL_MQTT_HOST");
	const QByteArray value = qgetenv("EMBER_PANEL_MQTT_PORT");
	const int port = value.isEmpty() ? 1883 : value.toInt();
	if (port < 1 || port > 65535 || (argc > 1 && !probe))
		return 2;
	if (mosquitto_lib_init() != MOSQ_ERR_SUCCESS)
		return 1;
	int result;
	{
		Panel panel;
		MqttClient client(host.isEmpty() ? "127.0.0.1" : host.constData(), port);
		panel.setMqtt(&client);
		QObject::connect(&client, &MqttClient::connectionChanged, &panel, &Panel::setConnectionState);
		QObject::connect(&client, &MqttClient::received, &panel, &Panel::applyMqttPayload);
		if (probe) {
			QObject::connect(&panel, &Panel::updated, &client, [&] {
				auto text = [&](const char *id) { return panel.findChild<QLabel *>(id)->text(); };
				if (!text("panel-clock").isEmpty() && text("panel-weather") == QStringLiteral("21.0 °C  ·  Clear")
				    && text("panel-status") == QStringLiteral("Home ready"))
					client.requestRefresh();
			});
			QObject::connect(&client, &MqttClient::published, &app, &QApplication::quit);
			QTimer::singleShot(16000, &app, [] { QApplication::exit(1); });
		}
		panel.showFullScreen();
		QTimer::singleShot(0, &client, &MqttClient::start);
		result = app.exec();
		if (probe) std::cout << "Panel event loop exited " << result << std::endl;
	}
	if (probe) std::cout << "Panel disconnected" << std::endl;
	mosquitto_lib_cleanup();
	return result;
}

#include "main.moc"
