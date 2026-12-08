import { Module } from '@nestjs/common';
import { ScheduleModule } from '@nestjs/schedule';
import { PrismaModule } from './prisma/prisma.module';
import { SensorModule } from './sensor/sensor.module';
import { WeatherModule } from './weather/weather.module';
import { PredictionModule } from './prediction/prediction.module';
import { GrowthStageModule } from './growth-stage/growth-stage.module';
import { PumpModule } from './pump/pump.module';
import { AuthModule } from './auth/auth.module';
import { DbViewerController } from './db-viewer/db-viewer.controller';

@Module({
  imports: [
    ScheduleModule.forRoot(),
    PrismaModule,
    AuthModule,
    SensorModule,
    WeatherModule,
    PredictionModule,
    GrowthStageModule,
    PumpModule,
  ],
  controllers: [DbViewerController],
})
export class AppModule {}

