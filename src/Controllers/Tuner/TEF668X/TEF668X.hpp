/*  SPDX-License-Identifier: GPL-3.0-or-later
 *
 *  FM-DX Tuner
 *  Copyright (C) 2023-2024  Konrad Kosmatka
 *
 *  This program is free software; you can redistribute it and/or
 *  modify it under the terms of the GNU General Public License
 *  as published by the Free Software Foundation; either version 3
 *  of the License, or (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 */

#ifndef FMDX_TUNER_TEF668X_H
#define FMDX_TUNER_TEF668X_H

#include "../TunerDriver.hpp"
#include "../../../Utils/RingBuffer.hpp"
#include "../../../Utils/Timer.hpp"
#include "../../../../Config.hpp"
#include "Lithio.hpp"
#include "I2cTef668x.hpp"

class TEF668X : public TunerDriver
{
public:
    void setup() override;
    bool start() override;
    void shutdown() override;
    void hello() override;
    void loop() override;

    void resetQuality() override;
    void resetRds() override;

    bool setMode(Mode value) override;
    bool setFrequency(uint32_t value, TuneFlags flags) override;
    bool setBandwidth(uint32_t value) override;
    bool setDeemphasis(uint32_t value) override;
    bool setAgc(uint32_t value) override;
    bool setAlignment(uint32_t value) override;
    bool setVolume(uint8_t value) override;
    bool setOutputMode(OutputMode value) override;
    bool setCustom(const char *name, const char *value) override;
    bool setOffset(int16_t value) override;
    bool setNoiseBlanker(uint8_t mode) override;
    bool setDxProfile(uint8_t profile) override;
    bool setPacs(uint16_t adjSens, uint16_t lowSens, uint16_t nomBwKhz, uint16_t attack) override;
    bool setBandwidthModBoost(uint16_t modBoost) override;
    bool setSoftMuteMode(uint8_t mode) override;
    bool setHighCutMode(uint8_t mode) override;
    bool setHighCutOptions(uint8_t mode) override;
    bool setLowCutFix(uint16_t freqHz) override;
    bool setStHiBlend(bool enabled) override;
    bool setRdsFirstPi(bool enabled) override;
    bool getDspState(uint8_t  &profile,
                     uint8_t  &rfAgcIdx,
                     uint8_t  &nbMode,
                     uint16_t &pacsAdjSens,
                     uint16_t &pacsLowSens,
                     uint16_t &pacsNominalBw,
                     uint16_t &pacsAttack,
                     uint16_t &pacsModBoost,
                     uint8_t  &softMuteMode,
                     uint8_t  &highCutMode,
                     uint8_t  &highCutOptions,
                     uint16_t &lowCutFix,
                     bool     &stHiBlend,
                     bool     &rdsFirstPi) override;
    bool getAgcAttenuation(uint16_t &input_att, uint16_t &feedback_att) override;
    bool getExtendedTelemetry(uint16_t &usn_01,
                              uint16_t &wam_01,
                              int16_t  &offset_01khz,
                              uint16_t &bw_khz,
                              uint16_t &mod_01,
                              uint16_t &softmute_01,
                              uint16_t &highcut_01,
                              uint16_t &stereo_01,
                              uint16_t &sthiblend_01) override;

    bool getQuality() override;
    int16_t getQualityRssi(QualityMode mode) override;
    int16_t getQualityCci(QualityMode mode) override;
    int16_t getQualityAci(QualityMode mode) override;
    int16_t getQualityModulation(QualityMode mode) override;
    int16_t getQualityOffset(QualityMode mode) override;
    int16_t getQualityBandwidth(QualityMode mode) override;
    bool getQualityStereo(QualityMode mode) override;
    
    const char* getName() override;
    uint16_t getVersion() override;
    bool isFmsi() override;
    const char* getPatchName() override;
    uint32_t getMinVhfFreq() override;
    uint32_t getMaxVhfFreq() override;
    uint8_t getCapsMask() override;

private:
    void setFrequencyFM(uint32_t value, TuneFlags flags);
    void setFrequencyAM(uint32_t value, TuneFlags flags);
    void resetDspDefaults();

    State readState();
    void readVersion();
    void readQuality();
    void readRds();
    bool readStereo();
    void patch();

    I2cTef668x i2c{LITHIO_I2C};
    char tuner[16];
    const char *patchName = "rom";
    uint16_t version = 0;
    bool fmsi = false;
    uint8_t qualityDelay;

    /* Extreme DX / DSP LAB runtime state */
    uint8_t  dxProfile = 0;       /* 0=STD, 1=URBAN, 2=EXTREME, 3=CUSTOM */
    uint8_t  rfAgcIdx = 0;        /* 0=92, 1=89, 2=87, 3=84 dBuV */
    uint16_t rfAgcStart = 920;    /* 830..920 (0.1 dBuV) */
    uint8_t  nbMode = 2;          /* 0=OFF, 1=LOW(500), 2=STD(1000), 3=MAX(1500) */
    uint16_t pacsAdjSens = 1000;  /* 500..1500 (0.1%) */
    uint16_t pacsLowSens = 1000;  /* 500..1500 (0.1%) */
    uint16_t pacsNominalBw = 236; /* kHz (56..311) */
    uint16_t pacsAttack = 300;    /* 100..400 */
    uint16_t pacsModBoost = 950;  /* 400..1330 (0.1%) */
    uint8_t  softMuteMode = 1;    /* 0=OFF, 1=DX(6dB), 2=STD(20dB) */
    uint8_t  highCutMode = 0;     /* 0=AUTO, 1=OFF, 2=4k, 3=3k, 4=2.2k */
    uint8_t  highCutOptions = 1;  /* V205: 1=IIR, 2=DeEmph, 3=FIR */
    uint16_t lowCutFix = 0;       /* V205: 0=OFF, 20..300 Hz */
    bool     stHiBlend = true;
    bool     rdsFirstPi = false;

    static constexpr uint32_t minHfFreq = 144;
    static constexpr uint32_t maxHfFreq = 27000;
    uint32_t minVhfFreq = 65000;
    static constexpr uint32_t maxVhfFreq = 108000;

    static constexpr Timer::Interval rdsInterval = 87 / 2;
    static constexpr Timer::Interval qualityInterval = (TUNER_I2C_CLOCK >= 200000L) ? 2 : 4;
    RingBuffer<int16_t, int32_t, 100 / qualityInterval> rssi;
    RingBuffer<uint16_t, uint32_t, 300 / qualityInterval> cci;
    RingBuffer<uint16_t, uint32_t, 300 / qualityInterval> bw;
    RingBuffer<uint16_t, uint32_t, 300 / qualityInterval> usn;
    RingBuffer<int16_t, int32_t, 300 / qualityInterval> freqOffset;
    RingBuffer<uint16_t, uint32_t, 120 / qualityInterval> mod;

    Timer timerQuality;
#if TUNER_TEF668X_RDS_DAVN == false
    Timer timerRds;
#endif
    Timer timerMute;
    Timer timerUnmute;
};

#endif
