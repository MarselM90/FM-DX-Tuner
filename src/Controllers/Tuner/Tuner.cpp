/*  SPDX-License-Identifier: GPL-3.0-or-later
 *
 *  FM-DX Tuner
 *  Copyright (C) 2023-2025  Konrad Kosmatka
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

#include <Arduino.h>
#include "../../Comm.hpp"
#include "Tuner.hpp"
#include "../../Utils/Utils.hpp"
#include "../../Protocol.h"
#include "../../../Config.hpp"
#include "../Led/Led.hpp"

void
Tuner::setup()
{
    this->driver.setup();
}

void
Tuner::hello()
{
    this->driver.hello();
    this->emitHardwareInfo();
    this->emitDspState();
}

void
Tuner::loop()
{
    this->driver.loop();

    if (this->scan.isActive())
    {
        this->scan.process();
        return;
    }

    this->handleRds();

    if (this->driver.getQuality())
    {
        if (timerQuality.process(Timer::Continous))
        {
            this->handleQuality();
        }
    }
    
    if (timerSquelch.process(Timer::Continous))
    {
        this->handleSquelch();
    }
}

const Command*
Tuner::getCommands(uint8_t *len)
{
    static constexpr Command commands[] =
    {
        { FMDX_TUNER_PROTOCOL_CANCEL, &this->cbCancel },
        { FMDX_TUNER_PROTOCOL_MODE, &this->cbMode },
        { FMDX_TUNER_PROTOCOL_TUNE, &this->cbFrequency },
        { FMDX_TUNER_PROTOCOL_DEEMPHASIS, &this->cbDeemphasis },
        { FMDX_TUNER_PROTOCOL_AGC, &this->cbAgc },
        { FMDX_TUNER_PROTOCOL_ALIGNMENT, &this->cbAlignment },
        { FMDX_TUNER_PROTOCOL_BANDWIDTH, &this->cbBandwidth },
        { FMDX_TUNER_PROTOCOL_VOLUME, &this->cbVolume },
        { FMDX_TUNER_PROTOCOL_SQUELCH, &this->cbSquelch },
        { FMDX_TUNER_PROTOCOL_OUTPUT_MODE, &this->cbOutputMode },
        { FMDX_TUNER_PROTOCOL_QUALITY, &this->cbQuality },
        { FMDX_TUNER_PROTOCOL_SCAN, &this->cbScan },
        { FMDX_TUNER_PROTOCOL_CUSTOM, &this->cbCustom },
        { FMDX_TUNER_PROTOCOL_OFFSET, &this->cbOffset },
        { FMDX_TUNER_PROTOCOL_NB, &this->cbNoiseBlanker },
        { FMDX_TUNER_PROTOCOL_AGC_READ, &this->cbAgcRead },
        { FMDX_TUNER_PROTOCOL_TELEMETRY, &this->cbTelemetryRead },
        { FMDX_TUNER_PROTOCOL_HWINFO, &this->cbHardwareInfo },
        { FMDX_TUNER_PROTOCOL_PROFILE, &this->cbDxProfile },
        { FMDX_TUNER_PROTOCOL_DSPLAB, &this->cbDspLab }
    };

    *len = sizeof(commands) / sizeof(Command);
    return commands;
}

bool
Tuner::start()
{
    if (this->driver.start())
    {
        constexpr Timer::Interval qualityInterval = 66;
        this->timerQuality.set(qualityInterval);

        constexpr Timer::Interval squelchInterval = 50;
        this->timerSquelch.set(squelchInterval);

#if LED_ENABLED && defined(LED_ID_POWER)
        led.on(LED_ID_POWER);
#endif

        return true;
    }

    return false;
}

void
Tuner::shutdown()
{
    this->driver.shutdown();

    this->timerQuality.unset();
    this->timerSquelch.unset();

#ifdef ARDUINO_ARCH_AVR
    /* Release SDA and SCL lines used by hardware I2C */
    TWCR = 0;
#endif

#if LED_ENABLED && defined(LED_ID_POWER)
    led.off(LED_ID_POWER);
#endif
}

void
Tuner::clear()
{
    this->driver.resetQuality();
    this->driver.resetRds();
    this->driver.piBuffer.clear();
    this->driver.rdsBuffer.clear();
}

void
Tuner::handleQuality()
{
    const auto pilot = this->driver.getQualityStereo(this->qualityMode);
    const auto rssi = this->driver.getQualityRssi(this->qualityMode);
    const auto cci = this->driver.getQualityCci(this->qualityMode);
    const auto aci = this->driver.getQualityAci(this->qualityMode);
    const auto bw = this->driver.getQualityBandwidth(this->qualityMode);

    Comm.print('S');

    if (this->stereo)
    {
        Comm.print(pilot ? 's' : 'm');
    }
    else
    {
        Comm.print(pilot ? 'S' : 'M');
    }

    Utils::serialDecimal(rssi, 2);

    Comm.print(',');
    Comm.print(cci, DEC);
    Comm.print(',');
    Comm.print(aci, DEC);
    Comm.print(',');
    Comm.print(bw, DEC);
    Comm.print('\n');

    this->telemetryCounter++;
    if (this->telemetryCounter >= 2)
    {
        this->telemetryCounter = 0;
        this->emitExtendedTelemetry();
    }

    this->agcCounter++;
    if (this->agcCounter >= 4)
    {
        this->agcCounter = 0;
        uint16_t in_att = 0, fb_att = 0;
        if (this->driver.getAgcAttenuation(in_att, fb_att))
        {
            Comm.print('U');
            Comm.print(in_att, DEC);
            Comm.print(',');
            Comm.print(fb_att, DEC);
            Comm.print('\n');
        }
    }
}

void
Tuner::handleRds()
{
    uint16_t pi;
    RdsPiBuffer::State piState = this->driver.piBuffer.get(pi);
    if (piState != RdsPiBuffer::STATE_INVALID)
    {
        Comm.print('P');
        Utils::serialHexPi(pi, (uint8_t)piState);
        Comm.print('\n');
    }

    uint16_t *rdsData;
    uint8_t rdsStatus;
    if (this->driver.rdsBuffer.get(&rdsData, &rdsStatus))
    {
        Comm.print('R');
#if TUNER_LEGACY_RDS_MSG == false
        Utils::serialHex16(rdsData[0]);
#endif
        Utils::serialHex16(rdsData[1]);
        Utils::serialHex16(rdsData[2]);
        Utils::serialHex16(rdsData[3]);
#if TUNER_LEGACY_RDS_MSG == false
        Utils::serialHex8(rdsStatus);
#else
        uint8_t legacyStatus = 0;
        legacyStatus |= (rdsStatus & B00110000) >> 4;
        legacyStatus |= (rdsStatus & B00001100);
        legacyStatus |= (rdsStatus & B00000011) << 4;
        Utils::serialHex8(legacyStatus);
#endif
        Comm.print('\n');
    }
}

void
Tuner::handleSquelch()
{
    constexpr TunerDriver::QualityMode qualityMode = TunerDriver::QUALITY_DEFAULT;

    int8_t value;
    switch (this->squelch.getMode())
    {
        case SquelchMode::SQUELCH_RSSI:
            value = (int8_t)(this->driver.getQualityRssi(qualityMode) / 100);
            break;

        case SquelchMode::SQUELCH_STEREO:
            value = (int8_t)this->driver.getQualityStereo(qualityMode);
            break;

        case SquelchMode::SQUELCH_CCI:
            value = (int8_t)(this->driver.getQualityCci(qualityMode));
            break;

        default:
            return;
    }

    this->squelch.process(value);
}

bool
Tuner::cbCancel(Controller *instance,
             const char *args)
{
    Tuner *tuner = (Tuner*)instance;
    (void)args;

    /* Cancel any ongoing asynchronous operation */

    /* Currently only scan is asynchronous */
    tuner->scan.stop();

    return true;
}

bool
Tuner::cbMode(Controller *instance,
              const char *args)
{
    Tuner *tuner = (Tuner*)instance;
    tuner->cbCancel(instance, NULL);
    const Mode value = (Mode)atol(args);

    const uint32_t prevFrequency = tuner->driver.getFrequency();
    const uint32_t prevStep = tuner->driver.getStep();
    if (tuner->driver.setMode(value))
    {
        tuner->clear();
        tuner->feedback(FMDX_TUNER_PROTOCOL_MODE, value);

        const uint32_t newFrequency = tuner->driver.getFrequency();
        const uint32_t newStep = tuner->driver.getStep();
        if (prevFrequency != newFrequency ||
            prevStep != newStep)
        {
            tuner->feedback2(FMDX_TUNER_PROTOCOL_TUNE, newFrequency, newStep);
        }

        return true;
    }

    return false;
}

bool
Tuner::cbFrequency(Controller *instance,
                   const char *args)
{
    Tuner *tuner = (Tuner*)instance;
    tuner->cbCancel(instance, NULL);
    const uint32_t value = atol(args);

    const Mode prevMode = tuner->driver.getMode();
    const uint32_t prevFrequency = tuner->driver.getFrequency();
    if (tuner->driver.setFrequency(value, TunerDriver::TUNE_DEFAULT))
    {
        const uint32_t newFrequency = tuner->driver.getFrequency();
        const uint32_t step = tuner->driver.getStep();
        const int32_t diff = prevFrequency - newFrequency;
        if (abs(diff) > step)
        {
            tuner->clear();
        }

        const uint32_t newMode = tuner->driver.getMode();
        if (prevMode != newMode)
        {
            tuner->feedback(FMDX_TUNER_PROTOCOL_MODE, newMode);
        }

        tuner->feedback2(FMDX_TUNER_PROTOCOL_TUNE, newFrequency, step);

        const uint32_t newAlignment = tuner->driver.getAlignment();
        tuner->feedback(FMDX_TUNER_PROTOCOL_ALIGNMENT, newAlignment);
        return true;
    }

    return false;
}

bool
Tuner::cbDeemphasis(Controller *instance,
                    const char *args)
{
    Tuner *tuner = (Tuner*)instance;
    tuner->cbCancel(instance, NULL);
    const uint32_t value = atol(args);

    if (tuner->driver.setDeemphasis(value))
    {
        tuner->feedback(FMDX_TUNER_PROTOCOL_DEEMPHASIS, value);
        return true;
    }

    return false;
}

bool
Tuner::cbAgc(Controller *instance,
             const char *args)
{
    Tuner *tuner = (Tuner*)instance;
    tuner->cbCancel(instance, NULL);
    const uint32_t value = atol(args);

    if (tuner->driver.setAgc(value))
    {
        tuner->feedback(FMDX_TUNER_PROTOCOL_AGC, value);
        tuner->emitDspState();
        return true;
    }

    return false;
}

bool
Tuner::cbAlignment(Controller *instance,
                   const char *args)
{
    Tuner *tuner = (Tuner*)instance;
    tuner->cbCancel(instance, NULL);
    const uint32_t value = atol(args);

    if (tuner->driver.setAlignment(value))
    {
        tuner->feedback(FMDX_TUNER_PROTOCOL_ALIGNMENT, tuner->driver.getAlignment());
        return true;
    }

    return false;
}

bool
Tuner::cbBandwidth(Controller *instance,
                   const char *args)
{
    Tuner *tuner = (Tuner*)instance;
    tuner->cbCancel(instance, NULL);
    const uint32_t value = atol(args);

    if (tuner->driver.setBandwidth(value))
    {
        tuner->feedback(FMDX_TUNER_PROTOCOL_BANDWIDTH, tuner->driver.getBandwidth());
        return true;
    }

    return false;
}

bool
Tuner::cbVolume(Controller *instance,
                const char *args)
{
    Tuner *tuner = (Tuner*)instance;
    tuner->cbCancel(instance, NULL);
    const uint32_t value = atol(args);
    
    if (value <= 100)
    {
        tuner->volume.setVolume((uint8_t)value);

        tuner->feedback(FMDX_TUNER_PROTOCOL_VOLUME, value);
        return true;
    }
    
    return false;
}

bool
Tuner::cbSquelch(Controller *instance,
                 const char *args)
{
    Tuner *tuner = (Tuner*)instance;
    tuner->cbCancel(instance, NULL);
    const int32_t value = atol(args);

    if (value < 0)
    {
        tuner->squelch.set(SQUELCH_STEREO, 1);
    }
    else if (value == 0)
    {
        tuner->squelch.set(SQUELCH_NONE, 0);
    }
    else
    {
        tuner->squelch.set(SQUELCH_RSSI, value);
    }

    tuner->feedback(FMDX_TUNER_PROTOCOL_SQUELCH, value);
    return true;
}

bool
Tuner::cbOutputMode(Controller *instance,
                    const char *args)
{
    Tuner *tuner = (Tuner*)instance;
    tuner->cbCancel(instance, NULL);
    const OutputMode value = (OutputMode)atol(args);

    if (tuner->driver.setOutputMode(value))
    {
        tuner->feedback(FMDX_TUNER_PROTOCOL_OUTPUT_MODE, value);
        tuner->stereo = (value == OUTPUT_MODE_STEREO);
        return true;
    }

    return false;
}

bool
Tuner::cbQuality(Controller *instance,
                 const char *args)
{
    Tuner *tuner = (Tuner*)instance;
    tuner->cbCancel(instance, NULL);
    const uint32_t value = atol(args);

    if (value <= 1000)
    {
        tuner->timerQuality.set(value);
        tuner->feedback(FMDX_TUNER_PROTOCOL_QUALITY, value);
        return true;
    }

    return false;
}

bool
Tuner::cbScan(Controller *instance,
              const char *args)
{
    Tuner *tuner = (Tuner*)instance;
    tuner->cbCancel(instance, NULL);

    switch (args[0])
    {
        case 'm':
        case '\0':
            tuner->scan.setRepeat(args[0] == 'm');
            return tuner->scan.start();

        case 'a':
            tuner->scan.setFrom(atol(args+1));
            return true;

        case 'b':
            tuner->scan.setTo(atol(args+1));
            return true;

        case 'c':
            tuner->scan.setStep(atol(args+1));
            return true;

        case 'w':
            tuner->scan.setBandwidth(atol(args+1));
            return true;

        case 'z':
            /* TODO: Antenna */
            break;
    }

    return false;
}

bool
Tuner::cbCustom(Controller *instance,
                const char *args)
{
    Tuner *tuner = (Tuner*)instance;
    tuner->cbCancel(instance, NULL);

    if (tuner->driver.setCustom("custom", args))
    {
        Comm.print(FMDX_TUNER_PROTOCOL_CUSTOM);
        Comm.print(args);
        Comm.print('\n');
        return true;
    }

    return false;
}

bool
Tuner::cbOffset(Controller *instance,
                const char *args)
{
    Tuner *tuner = (Tuner*)instance;
    tuner->cbCancel(instance, NULL);
    const int16_t value = (int16_t)atol(args);

    if (tuner->driver.setOffset(value))
    {
        Comm.print(FMDX_TUNER_PROTOCOL_OFFSET);
        Comm.print(value, DEC);
        Comm.print('\n');
        return true;
    }

    return false;
}

bool
Tuner::cbNoiseBlanker(Controller *instance,
                      const char *args)
{
    Tuner *tuner = (Tuner*)instance;
    tuner->cbCancel(instance, NULL);
    const uint8_t mode = (uint8_t)atol(args);

    if (tuner->driver.setNoiseBlanker(mode))
    {
        tuner->feedback(FMDX_TUNER_PROTOCOL_NB, mode);
        tuner->emitDspState();
        return true;
    }

    return false;
}

bool
Tuner::cbAgcRead(Controller *instance,
                 const char *args)
{
    (void)args;
    Tuner *tuner = (Tuner*)instance;
    if (tuner->scan.isActive())
    {
        return false;
    }
    uint16_t in_att = 0, fb_att = 0;
    if (tuner->driver.getAgcAttenuation(in_att, fb_att))
    {
        Comm.print('U');
        Comm.print(in_att, DEC);
        Comm.print(',');
        Comm.print(fb_att, DEC);
        Comm.print('\n');
        return true;
    }

    return false;
}

bool
Tuner::emitExtendedTelemetry()
{
    uint16_t usn_01 = 0, wam_01 = 0, bw_khz = 0, mod_01 = 0;
    int16_t offset_01khz = 0;
    uint16_t softmute_01 = 0, highcut_01 = 0, stereo_01 = 0, sthiblend_01 = 0;

    if (!this->driver.getExtendedTelemetry(usn_01, wam_01, offset_01khz, bw_khz, mod_01,
                                           softmute_01, highcut_01, stereo_01, sthiblend_01))
    {
        return false;
    }

    Comm.print('K');
    Comm.print(usn_01, DEC);
    Comm.print(',');
    Comm.print(wam_01, DEC);
    Comm.print(',');
    Comm.print(offset_01khz, DEC);
    Comm.print(',');
    Comm.print(bw_khz, DEC);
    Comm.print(',');
    Comm.print(mod_01, DEC);
    Comm.print(',');
    Comm.print(softmute_01, DEC);
    Comm.print(',');
    Comm.print(highcut_01, DEC);
    Comm.print(',');
    Comm.print(stereo_01, DEC);
    Comm.print(',');
    Comm.print(sthiblend_01, DEC);
    Comm.print('\n');
    return true;
}

bool
Tuner::cbTelemetryRead(Controller *instance,
                       const char *args)
{
    (void)args;
    Tuner *tuner = (Tuner*)instance;
    if (tuner->scan.isActive())
    {
        return false;
    }
    return tuner->emitExtendedTelemetry();
}

void
Tuner::emitHardwareInfo()
{
    Comm.print(FMDX_TUNER_PROTOCOL_HWINFO);
    Comm.print(this->driver.getName());
    Comm.print(',');
    Comm.print(this->driver.getVersion(), DEC);
    Comm.print(',');
    Comm.print(this->driver.isFmsi() ? 1 : 0, DEC);
    Comm.print(',');
    Comm.print(this->driver.getPatchName());
    Comm.print(',');
    Comm.print(this->driver.getMinVhfFreq(), DEC);
    Comm.print(',');
    Comm.print(this->driver.getMaxVhfFreq(), DEC);
    Comm.print(',');
    Comm.print(this->driver.getCapsMask(), DEC);
    Comm.print('\n');
}

bool
Tuner::emitDspState()
{
    uint8_t profile = 0, rfAgcIdx = 0, nbMode = 0, smMode = 0, hcMode = 0, hcOpt = 1;
    uint16_t adjSens = 1000, lowSens = 1000, nomBw = 236, attack = 300, modBoost = 950, lcFix = 0;
    bool sthb = true, firstPi = false;

    if (!this->driver.getDspState(profile, rfAgcIdx, nbMode,
                                  adjSens, lowSens, nomBw, attack, modBoost,
                                  smMode, hcMode, hcOpt, lcFix, sthb, firstPi))
    {
        return false;
    }

    Comm.print(FMDX_TUNER_PROTOCOL_DSPLAB);
    Comm.print(profile, DEC);
    Comm.print(',');
    Comm.print(rfAgcIdx, DEC);
    Comm.print(',');
    Comm.print(nbMode, DEC);
    Comm.print(',');
    Comm.print(adjSens, DEC);
    Comm.print(',');
    Comm.print(lowSens, DEC);
    Comm.print(',');
    Comm.print(nomBw, DEC);
    Comm.print(',');
    Comm.print(attack, DEC);
    Comm.print(',');
    Comm.print(modBoost, DEC);
    Comm.print(',');
    Comm.print(smMode, DEC);
    Comm.print(',');
    Comm.print(hcMode, DEC);
    Comm.print(',');
    Comm.print(hcOpt, DEC);
    Comm.print(',');
    Comm.print(lcFix, DEC);
    Comm.print(',');
    Comm.print(sthb ? 1 : 0, DEC);
    Comm.print(',');
    Comm.print(firstPi ? 1 : 0, DEC);
    Comm.print('\n');
    return true;
}

bool
Tuner::cbHardwareInfo(Controller *instance,
                      const char *args)
{
    (void)args;
    Tuner *tuner = (Tuner*)instance;
    if (tuner->scan.isActive())
    {
        return false;
    }
    tuner->emitHardwareInfo();
    return true;
}

bool
Tuner::cbDxProfile(Controller *instance,
                   const char *args)
{
    Tuner *tuner = (Tuner*)instance;
    tuner->cbCancel(instance, NULL);
    const uint8_t profile = (uint8_t)atol(args);

    if (tuner->driver.setDxProfile(profile))
    {
        tuner->feedback(FMDX_TUNER_PROTOCOL_PROFILE, profile);
        tuner->emitDspState();
        return true;
    }

    return false;
}

bool
Tuner::cbDspLab(Controller *instance,
                const char *args)
{
    Tuner *tuner = (Tuner*)instance;
    tuner->cbCancel(instance, NULL);

    if (args[0] == '\0' || args[0] == 'q')
    {
        return tuner->emitDspState();
    }

    bool ok = false;
    switch (args[0])
    {
        case 'p':
        {
            /* Jp<adj>,<low>,<nomBwKhz>,<attack> */
            char *p1 = NULL;
            char *p2 = NULL;
            char *p3 = NULL;
            const uint16_t adj = (uint16_t)strtol(args + 1, &p1, 10);
            if (p1 && *p1 == ',')
            {
                const uint16_t low = (uint16_t)strtol(p1 + 1, &p2, 10);
                if (p2 && *p2 == ',')
                {
                    const uint16_t nom = (uint16_t)strtol(p2 + 1, &p3, 10);
                    if (p3 && *p3 == ',')
                    {
                        const uint16_t atk = (uint16_t)atol(p3 + 1);
                        ok = tuner->driver.setPacs(adj, low, nom, atk);
                    }
                }
            }
            break;
        }

        case 'm':
            ok = tuner->driver.setBandwidthModBoost((uint16_t)atol(args + 1));
            break;

        case 's':
            ok = tuner->driver.setSoftMuteMode((uint8_t)atol(args + 1));
            break;

        case 'h':
            ok = tuner->driver.setHighCutMode((uint8_t)atol(args + 1));
            break;

        case 'f':
            ok = tuner->driver.setHighCutOptions((uint8_t)atol(args + 1));
            break;

        case 'l':
            ok = tuner->driver.setLowCutFix((uint16_t)atol(args + 1));
            break;

        case 'b':
            ok = tuner->driver.setStHiBlend(atol(args + 1) != 0);
            break;

        case 'r':
            ok = tuner->driver.setRdsFirstPi(atol(args + 1) != 0);
            break;

        default:
            return false;
    }

    if (ok)
    {
        tuner->emitDspState();
    }
    return ok;
}

void
Tuner::feedback(const char *message,
                uint32_t    value)
{
    Comm.print(message);
    Comm.print(value, DEC);
    Comm.print('\n');
}


void
Tuner::feedback2(const char *message,
                 uint32_t    value,
                 uint32_t    value2)
{
    Comm.print(message);
    Comm.print(value, DEC);
    Comm.print(",");
    Comm.print(value2, DEC);
    Comm.print('\n');
}

