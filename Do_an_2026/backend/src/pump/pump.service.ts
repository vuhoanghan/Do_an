import { Injectable, Logger, OnModuleInit, BadRequestException } from '@nestjs/common';
import { Interval } from '@nestjs/schedule';
import { PrismaService } from '../prisma/prisma.service';
import * as mqtt from 'mqtt';

export interface AutoSensorReading {
  temp: number;
  soilMoisture: number;
  lux?: number;
}

@Injectable()
export class PumpService implements OnModuleInit {
  private readonly logger = new Logger(PumpService.name);
  private readonly MQTT_TOPIC = 'bkhn/thang/pump/control';
  private readonly MQTT_CONFIG_TOPIC = 'bkhn/thang/pump/config';
  private readonly MQTT_HEARTBEAT_TOPIC = 'bkhn/thang/backend/heartbeat';
  private mqttClient: mqtt.MqttClient;

  constructor(private prisma: PrismaService) {
    // Kết nối MQTTS tới HiveMQ Cloud với TLS + xác thực
    const mqttUrl = process.env.MQTT_URL || 'mqtts://xxxxxxxxxxxx.s1.eu.hivemq.cloud:8883';
    this.mqttClient = mqtt.connect(mqttUrl, {
      username: process.env.MQTT_USER,
      password: process.env.MQTT_PASS,
      rejectUnauthorized: true, // Xác thực chứng chỉ TLS
    });
    
    this.mqttClient.on('connect', () => {
      this.logger.log('MQTTS Client connected to HiveMQ Cloud for Pump Control');
      this.publishPumpConfig().catch((err) =>
        this.logger.error('Failed to publish initial pump config: ' + err.message),
      );
      this.publishHeartbeat();
    });

    this.mqttClient.on('error', (err) => {
      this.logger.error('MQTTS Client error: ' + err.message);
    });
  }

  async onModuleInit() {
    // Ensure PumpState with ID=1 exists upon start
    try {
      const state = await this.prisma.pumpState.findUnique({ where: { id: 1 } });
      if (!state) {
        await this.prisma.pumpState.create({
          data: { id: 1, isAuto: true, isOn: false },
        });
        this.logger.log('Seeded initial Pump State (Auto=true, isOn=false)');
      }
    } catch (e) {
      this.logger.warn('Could not seed PumpState. DB might not be pushed.' + e.message);
    }
  }

  @Interval(15000)
  publishHeartbeat() {
    if (this.mqttClient?.connected) {
      this.mqttClient.publish(
        this.MQTT_HEARTBEAT_TOPIC,
        JSON.stringify({ online: true, ts: Date.now() }),
        { qos: 0, retain: false },
      );
    }
  }

  async publishPumpConfig() {
    if (!this.mqttClient?.connected) return;
    const [state, activeStage] = await Promise.all([
      this.getPumpState(),
      this.prisma.growthStage.findFirst({ where: { isActive: true } }),
    ]);

    const configPayload = JSON.stringify({
      isAuto: state.isAuto,
      isOn: state.isOn,
      moistureMin: activeStage?.moistureMin ?? 70,
      moistureMax: activeStage?.moistureMax ?? 80,
      tempMax: activeStage?.tempMax ?? 30,
    });

    this.mqttClient.publish(this.MQTT_CONFIG_TOPIC, configPayload, { qos: 1, retain: true }, (error) => {
      if (error) {
        this.logger.error(`Failed to publish MQTTS -> ${this.MQTT_CONFIG_TOPIC}: ${configPayload}`, error);
      } else {
        this.logger.log(`Published retained config -> ${this.MQTT_CONFIG_TOPIC}: ${configPayload}`);
      }
    });
  }

  async getPumpState() {
    let state = await this.prisma.pumpState.findUnique({ where: { id: 1 } });
    if (!state) {
      state = await this.prisma.pumpState.create({ data: { id: 1 } });
    }
    return state;
  }

  async setMode(isAuto: boolean) {
    const updated = await this.prisma.pumpState.update({
      where: { id: 1 },
      data: { isAuto },
    });
    this.logger.log(`Pump mode changed. isAuto: ${isAuto}`);
    if (isAuto) {
      const evaluated = await this.evaluateAutoControl(undefined, true);
      await this.publishPumpConfig();
      return evaluated;
    }
    await this.publishPumpConfig();
    return updated;
  }

  /**
   * Evaluate latest (or provided) sensor data against active growth stage & weather forecast
   * and trigger the pump accordingly when in Auto mode.
   */
  async evaluateAutoControl(reading?: AutoSensorReading, forcePublish = false) {
    const state = await this.getPumpState();
    if (!state.isAuto) return state;

    const activeStage = await this.prisma.growthStage.findFirst({
      where: { isActive: true },
    });
    if (!activeStage) {
      this.logger.warn('Auto evaluation skipped: no active growth stage found.');
      return state;
    }

    let currentReading = reading;
    if (!currentReading) {
      const latest = await this.prisma.sensorData.findFirst({
        orderBy: { timestamp: 'desc' },
      });
      if (!latest) {
        this.logger.warn('Auto evaluation skipped: no sensor data available yet.');
        return state;
      }
      currentReading = {
        temp: latest.airTemperature,
        soilMoisture: latest.soilMoisture,
        lux: latest.lightIntensity,
      };
    }

    let shouldTurnOnPump = false;
    let blockPumpDueToWeather = false;
    let forceOffDueToHighMoisture = false;

    const now = new Date();
    const tomorrow = new Date(now.getTime() + 24 * 60 * 60 * 1000);

    try {
      const forecast = await this.prisma.weatherData.findFirst({
        where: {
          isForecast: true,
          date: {
            gte: now,
            lte: tomorrow,
          },
        },
        orderBy: { createdAt: 'desc' },
      });

      if (forecast) {
        if (forecast.rainVolume > 5 || (forecast.rainProbability > 70 && forecast.rainVolume > 2)) {
          this.logger.warn(
            `[SMART ADVICE] Dự báo có mưa (Xác suất: ${forecast.rainProbability}%, Lượng mưa: ${forecast.rainVolume}mm). Hệ thống tự động chặn bơm tưới để tránh ngập úng gốc cây.`,
          );
          blockPumpDueToWeather = true;
        }
        if (forecast.avgTemp > 35 && forecast.rainProbability < 20) {
          this.logger.warn(
            `[SMART ADVICE] Hôm nay trời nắng gắt (Nhiệt độ dự báo: ${forecast.avgTemp}°C). Bà con nên có phương án tưới bù nước sớm để cây tránh mất nước.`,
          );
        }
      }
    } catch (err) {
      this.logger.error('Lỗi truy vấn dữ liệu thời tiết: ' + err.message);
    }

    const { temp, soilMoisture, lux } = currentReading;

    if (activeStage.tempMin !== null && temp < activeStage.tempMin) {
      this.logger.warn(`[CẢNH BÁO] Nhiệt độ (${temp}°C) quá thấp. Ngưỡng: >= ${activeStage.tempMin}°C (${activeStage.name})`);
    }
    if (activeStage.tempMax !== null && temp > activeStage.tempMax) {
      this.logger.warn(`[CẢNH BÁO] Nhiệt độ (${temp}°C) quá cao. Ngưỡng: <= ${activeStage.tempMax}°C (${activeStage.name})`);
      if (activeStage.moistureMin === null || soilMoisture < activeStage.moistureMin) {
        shouldTurnOnPump = true;
      }
    }

    if (activeStage.moistureMin !== null && soilMoisture < activeStage.moistureMin) {
      this.logger.warn(`[CẢNH BÁO] Độ ẩm đất (${soilMoisture.toFixed(1)}%) dưới mức yêu cầu. Ngưỡng: >= ${activeStage.moistureMin}% (${activeStage.name})`);
      shouldTurnOnPump = true;
    }
    if (activeStage.moistureMax !== null && soilMoisture > activeStage.moistureMax) {
      this.logger.warn(`[CẢNH BÁO] Độ ẩm đất (${soilMoisture.toFixed(1)}%) quá cao. Ngưỡng: <= ${activeStage.moistureMax}% (${activeStage.name}). Tắt bơm để tránh ngập úng.`);
      forceOffDueToHighMoisture = true;
    }

    if (lux !== undefined) {
      if (activeStage.lightMin !== null && lux < activeStage.lightMin) {
        this.logger.warn(`[CẢNH BÁO] Cường độ sáng (${lux} lux) thấp. Cần >= ${activeStage.lightMin} lux (${activeStage.name})`);
      }
      if (activeStage.lightMax !== null && lux > activeStage.lightMax) {
        this.logger.warn(`[CẢNH BÁO] Cường độ sáng (${lux} lux) cao. Cần <= ${activeStage.lightMax} lux (${activeStage.name})`);
      }
    }

    if (forceOffDueToHighMoisture) {
      this.logger.log(`[OVERRIDE] Đất quá ướt (${soilMoisture.toFixed(1)}% > ${activeStage.moistureMax}%). Tắt bơm để tránh ngập úng gốc cây.`);
      shouldTurnOnPump = false;
    } else if (blockPumpDueToWeather && soilMoisture > 15) {
      this.logger.log(`[OVERRIDE] Bơm bị vô hiệu hóa vì dự báo có mưa, dù các chỉ số khác có thể yêu cầu bật bơm.`);
      shouldTurnOnPump = false;
    } else if (blockPumpDueToWeather && soilMoisture <= 15) {
      this.logger.warn(`[EMERGENCY] Độ ẩm đất QUÁ THẤP (${soilMoisture.toFixed(1)}%), bỏ qua dự báo thời tiết và tiến hành bật bơm khẩn cấp cứu cây!`);
      shouldTurnOnPump = true;
    }

    if (forcePublish) {
      return this.triggerPump(shouldTurnOnPump);
    }
    return this.autoTriggerPump(shouldTurnOnPump);
  }

  async manualToggle(isOn: boolean) {
    const state = await this.getPumpState();
    if (state.isAuto) {
      throw new BadRequestException('Cannot manually toggle pump while in Auto mode.');
    }
    return this.triggerPump(isOn);
  }

  async autoTriggerPump(isOn: boolean) {
    const state = await this.getPumpState();
    if (!state.isAuto) return state; // Ignore auto trigger if in manual mode
    
    // Check if the state actually changes to avoid spamming MQTT
    if (state.isOn !== isOn) {
      return this.triggerPump(isOn);
    }
    return state;
  }

  private async triggerPump(isOn: boolean) {
    // 1. Publish to MQTT via Native Client
    const stateStr = isOn ? 'ON' : 'OFF';
    const payload = JSON.stringify({ state: stateStr });
    
    this.mqttClient.publish(this.MQTT_TOPIC, payload, { qos: 1 }, (error) => {
      if (error) {
        this.logger.error(`Failed to publish MQTTS -> ${this.MQTT_TOPIC}: ${payload}`, error);
      } else {
        this.logger.log(`Published MQTTS -> ${this.MQTT_TOPIC}: ${payload}`);
      }
    });

    // 2. Update DB State
    const updated = await this.prisma.pumpState.update({
      where: { id: 1 },
      data: { isOn },
    });
    await this.publishPumpConfig();
    return updated;
  }
}
