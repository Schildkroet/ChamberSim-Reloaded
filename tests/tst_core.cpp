/*
 * This file is part of ChamberSim Reloaded.
 *
 * Copyright (C) 2026 Schildkroet
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QtTest>

#include "burnfactors.h"
#include "chronograph.h"
#include "dates.h"
#include "log.h"
#include "database.h"
#include "dbfields.h"
#include "language.h"
#include "loadbuilder.h"
#include "loadfile.h"
#include "barrel.h"
#include "shotparts.h"
#include "measurement.h"
#include "numeric.h"
#include "physicalpowders.h"
#include "primer.h"
#include "projectdata.h"
#include "powderfit.h"
#include "powdersearch.h"
#include "simconfig.h"
#include "reference.h"
#include "report.h"
#include "reportformat.h"
#include "wiki.h"
#include "units.h"
#include "obt.h"
#include "solver.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <limits>

// The sample loads are in tests/fixtures. The original's plain database comes from the original program and is not in the
// repository (.gitignore): without it (CI) the tests that need it are skipped.
#define REQUIRE_PLAIN_DB()                                                                                                                 \
    if (!QFile::exists(QStringLiteral(CSR_SOURCE_DIR "/tools/GordonsReloadingTool.plain.db"))) QSKIP("plain database not available")

using namespace Qt::StringLiterals;

class CoreTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void boreCrossSectionFromTheRifling();
    void shotshellPartsChangeTheFactors();
    void loadFileReadsSections();
    void loadFileRoundTrip();
    void loadFileKeepsAppendix();
    void loadFileFormats();
    void loadFileKeepsLeakageAndLadderSteps();
    void measurementReadsTheOriginalsBlock();
    void measurementWritesBackWithoutLosingData();
    void measurementSeveralBlocks();
    void powderSearchFindsTheCharge();
    void chronographFiles();
    void chronographFilesOfOtherMakers();
    void loggingFiltersByLevel();
    void burnRateCurveIsContinuous();
    void bulletJumpLowersThePressure();
    void datesAreStoredAsIso();
    void shotshellModel();
    void databaseImages();
    void ownRecordsKeepTheirPhotos();
    void loadWithoutCaliberRecord();
    void burnFactorsFollowTheModel();
    void calibrationProfiles();
    void physicalModel();
    void physicalBurnInLoad();
    void tailEstimates();
    void caseLengthChange();
    void sebertDefault();
    void saamiColumnMigration();
    void powderFitPhysicalValues();
    void powderFitKeepsTheGrainAndTheOrderOfZ();
    void missingBulkDensityIsInvalidInput();
    void throatAngleIsNoLength();
    void caliberRecordLeavesTheSourceOut();
    void reportNamesALateBurnout();
    void bulletFile();
    void physicalCaliberScale();
    void measurementStatistics();
    void measurementIgnoredShotsAndRemarks();
    void measurementIgnoredSeriesAndConditions();
    void simInputFromLoad();
    void chargeTooHighIsRejected();
    void invalidInputNamesTheField();
    void temperatureCoefficients();
    void fastPowdersAndCovolume();
    void solverMatchesMomentumRule();
    void optimalBarrelTimeNodes();
    void derivedOutputsMatchReference_data();
    void derivedOutputsMatchReference();
    void chargeRuleMatchesTheOriginal();
    void ratiosMatchTheOriginalsScreen();
    void bulletBaseTypesChangeTheChamberVolume();
    void ladderStepsDescendFromTheSelectedCharge();
    void ladderEdgeCases();
    void nonFiniteInputIsRejected();
    void solverVersusReference_data();
    void solverVersusReference();
    void databaseOpensPlainFile();
    void ownDatabaseTakesNewRecords();
    void ownDatabaseWorksWithoutTheOriginal();
    void ownDatabaseNeverStoresNull();
    void projectRecordsArePartOfTheDatabase();
    void ownRecordsOfOlderVersionsMoveUp();
    void powderFitFindsTheBurnRate();
    void languageResolution_data();
    void languageResolution();
    void normalizeLanguageTags();
    void unitConversions_data();
    void unitConversions();
    void unitSystemsAndParsing();
    void reportNumberFormats_data();
    void reportNumberFormats();
    void wikiBasicFormatting();
    void wikiBlocks();
    void wikiTables();
    void wikiImagesLinksAndTags();
    void wikiEscapesHostileInput();
    void wikiPageBreak();
    void reportPlaceholders();
    void reportUnitsInPlaceholders();
    void reportDataFromALoad();
    void defaultReportRendersEverything();
    void loadBuilderMatchesOriginal();
    void loadBuilderDefaultsAreSane();
    void replacingThePowderKeepsTheRest();
    void replacingTheBulletUpdatesGeometry();
    void replacingTheCaliberCanResetDependentValues();
    void primerGivesTheStartPressure();
    void smallPistolPrimerSwapChangesNothing();
    void sebertBetweenZeroAndOneIsKept();
    void leadBulletSlidesMoreEasily();
};

void CoreTest::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);  // the own database must not be the user's
    QCoreApplication::setApplicationVersion(u"9.9"_s);
}

// The shell, wad and primer a shotshell load names scale the model (data/shotshell/parts.json); nothing named, or an unknown id: no change.
void CoreTest::shotshellPartsChangeTheFactors()
{
    csr::setShotPartsFile(QStringLiteral(CSR_SOURCE_DIR "/data/shotshell/parts.json"));
    csr::EntryList caliber;
    caliber.set(u"shotshell", u"true"_s);
    QCOMPARE(csr::shotFactorsOf(caliber).capacity, 1.0);
    const auto *remington = csr::findShotPart(csr::ShotPart::Shell, u"remington-sts-nitro-27-gun-club"_s);
    const auto *federal = csr::findShotPart(csr::ShotPart::Shell, u"federal-gold-medal-plastic"_s);
    QVERIFY(remington && federal);
    QVERIFY(remington->capacityScale < 1.0 && federal->capacityScale > 1.0);  // the Remington hull gives the higher pressure
    caliber.set(u"shothull", u"remington-sts-nitro-27-gun-club"_s);
    QCOMPARE(csr::shotFactorsOf(caliber).capacity, remington->capacityScale);
    caliber.set(u"shotprimer", u"win209"_s);  // the factors of the parts multiply
    const auto *primer = csr::findShotPart(csr::ShotPart::Primer, u"win209"_s);
    QVERIFY(primer);
    QCOMPARE(csr::shotFactorsOf(caliber).capacity, remington->capacityScale * primer->capacityScale);
    caliber.set(u"shothull", u"unknown"_s);
    QCOMPARE(csr::shotFactorsOf(caliber).capacity, primer->capacityScale);
    // groups of similar parts for those who do not know the exact one: low-pressure parts have more powder space than medium ones, those more than high ones
    for (const csr::ShotPart part : csr::kShotParts)
    {
        const auto &groups = csr::shotPartGroups(part);
        QCOMPARE(groups.size(), std::size_t(3));
        QVERIFY(groups[0].group && groups[0].rank == u"low"_s && groups[2].rank == u"high"_s);
        QVERIFY(groups[0].capacityScale > groups[1].capacityScale && groups[1].capacityScale > groups[2].capacityScale);
        QVERIFY(!groups[0].members.isEmpty());
        QCOMPARE(csr::findShotPart(part, u"group-low"_s), &groups[0]);
    }
    caliber.set(u"shothull", u"group-high"_s);
    caliber.set(u"shotprimer", QString());
    QCOMPARE(csr::shotFactorsOf(caliber).capacity, csr::shotPartGroups(csr::ShotPart::Shell)[2].capacityScale);
    // the simulation: the same load with the Remington hull peaks higher than with the Federal one
    csr::SimInput in;
    in.shotshell = true;
    in.boreArea_mm2 = 260.16;
    in.caseVolume_cm3 = 17.24;
    in.caseLength_mm = 70.0;
    in.bulletDiameter_mm = 18.2;
    in.bulletMass_g = 30.85;
    in.bulletLength_mm = in.seatingDepth_mm = 40.5;
    in.charge_g = 1.13;
    in.barrelLength_mm = 711.0;
    in.startPressure_bar = 20.0;
    in.heatQex_kJkg = 4000.0;
    in.density_kgm3 = 1600.0;
    in.kappa = 1.23;
    in.vivacityBa = 11.0;
    in.z1 = 0.3;
    in.z2 = 0.6;
    const double plain = csr::simulate(in).maxPressure_bar;
    in.shotCapacityScale = remington->capacityScale;
    in.shotEnergyScale = remington->energyScale;
    const double high = csr::simulate(in).maxPressure_bar;
    in.shotCapacityScale = federal->capacityScale;
    in.shotEnergyScale = federal->energyScale;
    const double low = csr::simulate(in).maxPressure_bar;
    QVERIFY2(plain > 100.0 && high > plain && low < plain, qPrintable(u"%1 %2 %3"_s.arg(plain).arg(high).arg(low)));
}

// Q of the C.I.P. sheets from F, Z, N and b.
void CoreTest::boreCrossSectionFromTheRifling()
{
    QVERIFY(std::abs(csr::boreCrossSection_mm2(10.25, 10.49, 6, 3.6) / 85.16 - 1.0) < 0.002);  // 10.3 Capra
    QVERIFY(std::abs(csr::boreCrossSection_mm2(7.89, 8.2, 4, 4.4) / 51.78 - 1.0) < 0.005);     // 8 x 57 IS
    QCOMPARE(csr::boreCrossSection_mm2(10.0, 10.0, 6, 3.0), std::numbers::pi / 4.0 * 100.0);   // no groove depth
    QCOMPARE(csr::boreCrossSection_mm2(10.0, 10.4, 0, 3.0), std::numbers::pi / 4.0 * 100.0);   // smooth bore
    QCOMPARE(csr::boreCrossSection_mm2(10.0, 9.0, 6, -3.0), std::numbers::pi / 4.0 * 100.0);   // nonsense input does not subtract
}

void CoreTest::loadFileReadsSections()
{
    QString err;
    const auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"), &err);
    QVERIFY2(lf.has_value(), qPrintable(err));
    QCOMPARE(lf->title, u"8 x 57 IS (8 x 57 JS) Sellier-Bellot, FMJ-BT #2910, 0.323, 196.00 grain Vihtavuori N150"_s);
    QCOMPARE(lf->caliber.text(u"CaliberName"), u"8 x 57 IS (8 x 57 JS)"_s);
    QCOMPARE(lf->caliber.number(u"casevol"), 4.110028050688221);
    QCOMPARE(lf->gun.number(u"xe"), 600.0);
    QCOMPARE(lf->propellant.text(u"pname"), u"N150"_s);
    QVERIFY(!lf->caliberFile.entries().empty());
    QCOMPARE(lf->caliberFile.text(u"cippdf"), u"https://bobp.cip-bobp.org/uploads/tdcc/tab-i/8-x-57-is-en.pdf"_s);
    QVERIFY(!lf->caliber.flag(u"shotshell"));
}

void CoreTest::loadFileRoundTrip()
{
    const auto a = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(a);
    const auto b = csr::LoadFile::parse(a->toXml());
    QVERIFY(b);
    QCOMPARE(b->title, a->title);
    QCOMPARE(b->caliberFile.entries().size(), a->caliberFile.entries().size());
    for (const auto sel : {&csr::LoadFile::caliber, &csr::LoadFile::gun, &csr::LoadFile::projectile, &csr::LoadFile::propellant,
                           &csr::LoadFile::caliberFile, &csr::LoadFile::config})
    {
        const auto &ea = ((*a).*sel).entries();
        const auto &eb = ((*b).*sel).entries();
        QCOMPARE(eb.size(), ea.size());
        for (std::size_t i = 0; i < ea.size(); ++i)
        {
            QCOMPARE(eb[i].name, ea[i].name);
            QCOMPARE(eb[i].value, ea[i].value);
            QCOMPARE(eb[i].unit, ea[i].unit);
        }
    }
}

void CoreTest::loadFileFormats()
{
    auto original = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/measurements.grtload"));
    QVERIFY(original);
    QCOMPARE(original->source, csr::FileFormat::Original);
    QCOMPARE(csr::formatForPath(u"/x/a.grtload"_s), csr::FileFormat::Original);
    QCOMPARE(csr::formatForPath(u"/x/a.GRTLOAD"_s), csr::FileFormat::Original);
    QCOMPARE(csr::formatForPath(u"/x/a.csrload"_s), csr::FileFormat::Reload);
    QCOMPARE(csr::formatForPath(u"/x/a"_s), csr::FileFormat::Reload);

    // this program's format: its own root element (the original does not open it), the same content
    const QByteArray own = original->toXml();
    QVERIFY(own.contains("<ChamberSimReloaded format=\"2\""));
    QVERIFY(own.contains("<load>"));
    QVERIFY(!own.contains("GordonsReloadingTool"));
    QVERIFY(!own.contains("InnerBallistikInput"));
    const auto back = csr::LoadFile::parse(own);
    QVERIFY(back);
    QCOMPARE(back->source, csr::FileFormat::Reload);
    QCOMPARE(back->title, original->title);
    QCOMPARE(back->projectile.number(u"mp"), original->projectile.number(u"mp"));
    QCOMPARE(back->appendixXml.count(u"<shot "_s), original->appendixXml.count(u"<shot "_s));

    // the data the original does not know has its own sections; the export for the original leaves it out
    auto extra = *original;
    extra.propellant.set(u"physBa", u"0.55"_s);
    extra.propellant.set(u"physRef", u"1 2 3 4"_s);
    extra.caliber.set(u"shothull", u"low pressure shells"_s);
    const QByteArray withExtra = extra.toXml();
    QVERIFY(withExtra.contains("<physical>"));
    QVERIFY(withExtra.contains("<shotshell>"));
    QVERIFY(withExtra.indexOf("<physical>") > withExtra.indexOf("</propellant>"));
    QVERIFY(withExtra.indexOf("physBa") > withExtra.indexOf("<physical>"));
    QVERIFY(withExtra.indexOf("shothull") > withExtra.indexOf("<shotshell>"));
    const auto extraBack = csr::LoadFile::parse(withExtra);
    QVERIFY(extraBack);
    QCOMPARE(extraBack->propellant.number(u"physBa"), 0.55);
    QCOMPARE(extraBack->propellant.text(u"physRef"), u"1 2 3 4"_s);
    QCOMPARE(extraBack->caliber.text(u"shothull"), u"low pressure shells"_s);
    QVERIFY(!own.contains("<physical>"));  // none when there is nothing
    const QByteArray forOriginal = extra.toXml(csr::FileFormat::Original);
    QVERIFY(!forOriginal.contains("physBa"));
    QVERIFY(!forOriginal.contains("shothull"));
    QVERIFY(!forOriginal.contains("<physical>"));
    // an older file with the entries inside the original's sections still reads
    QByteArray inlineXml = forOriginal;
    inlineXml.replace("</propellant>", "<input name=\"physBa\" value=\"0.7\" unit=\"\" type=\"decimal\" descr=\"\" /></propellant>");
    const auto older = csr::LoadFile::parse(inlineXml);
    QVERIFY(older);
    QCOMPARE(older->propellant.number(u"physBa"), 0.7);

    // the export for the original is written by the file name
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString exported = dir.filePath(u"x.grtload"_s);
    QVERIFY(back->write(exported));
    QFile f(exported);
    QVERIFY(f.open(QIODevice::ReadOnly));
    QVERIFY(f.readAll().contains("<GordonsReloadingTool"));
    QCOMPARE(csr::LoadFile::read(exported)->source, csr::FileFormat::Original);
    QString err;
    QVERIFY(!csr::LoadFile::parse("<other/>", &err));
    QVERIFY(!err.isEmpty());
}

void CoreTest::loadFileKeepsLeakageAndLadderSteps()
{
    // data of the original that this program does not simulate: child elements of <gun> and <propellant>
    QFile f(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray plain = f.readAll();
    const auto none = csr::LoadFile::parse(plain);
    QVERIFY(none && !csr::hasGasLeakage(*none) && !csr::hasCustomLadderSteps(*none));

    QByteArray xml = plain;
    xml.replace("</gun>", "<leakagegroup><leakage><var name=\"position\" value=\"300\" unit=\"mm\"/>"
                          "<var name=\"name\" value=\"A &amp; B\"/></leakage></leakagegroup></gun>");
    xml.replace("</propellant>", "<laddersteps><var name=\"mcstep\" value=\"0.05\" unit=\"g\"/>"
                                 "<var name=\"mcstep\" value=\"0.02\" unit=\"g\"/></laddersteps></propellant>");
    auto lf = csr::LoadFile::parse(xml);
    QVERIFY(lf);
    QCOMPARE(lf->gun.entries().size(), none->gun.entries().size());
    lf->propellant.set(u"physBa", u"0.55"_s);  // the <physical> section shares the list: the steps must not be written twice

    for (const auto format : {csr::FileFormat::Reload, csr::FileFormat::Original})
    {
        const QByteArray out = lf->toXml(format);
        QCOMPARE(out.count("<leakagegroup>"), 1);
        QCOMPARE(out.count("<laddersteps>"), 1);
        QCOMPARE(out.count("mcstep"), 2);
        QVERIFY(out.indexOf("<leakagegroup>") > out.indexOf("<gun>") && out.indexOf("</leakagegroup>") < out.indexOf("</gun>"));
        QVERIFY(out.indexOf("<laddersteps>") > out.indexOf("<propellant>"));
        QVERIFY(out.indexOf("</laddersteps>") < out.indexOf("</propellant>"));
        const auto back = csr::LoadFile::parse(out);
        QVERIFY(back && csr::hasGasLeakage(*back) && csr::hasCustomLadderSteps(*back));
        QCOMPARE(back->gun.extraXml(), lf->gun.extraXml());  // the escaped name too
        QCOMPARE(back->propellant.extraXml(), lf->propellant.extraXml());
    }

    csr::removeCustomLadderSteps(*lf);
    QVERIFY(!csr::hasCustomLadderSteps(*lf));
    QVERIFY(csr::hasGasLeakage(*lf));
    QVERIFY(!lf->toXml().contains("laddersteps"));

    // empty groups (uniform steps, no opening) are kept but say nothing; the steps can also be an encoded input
    xml = plain;
    xml.replace("</gun>", "<leakagegroup/></gun>");
    xml.replace("</propellant>", "<laddersteps/></propellant>");
    auto other = csr::LoadFile::parse(xml);
    QVERIFY(other && !csr::hasGasLeakage(*other) && !csr::hasCustomLadderSteps(*other));
    QVERIFY(other->toXml(csr::FileFormat::Original).contains("<laddersteps/>"));
    other->propellant.set(u"laddersteps", u"<grtladder><laddersteps><var name=\"mcstep\" value=\"0.05\"/></laddersteps></grtladder>"_s);
    QVERIFY(csr::hasCustomLadderSteps(*other));
    csr::removeCustomLadderSteps(*other);
    QVERIFY(!other->propellant.find(u"laddersteps"));
}

void CoreTest::loadFileKeepsAppendix()
{
    const auto a = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/measurements.grtload"));
    QVERIFY(a);
    QVERIFY(a->appendixXml.contains(u"<Measurement"_s));
    QVERIFY(a->appendixXml.contains(u"<shot"_s));
    const auto b = csr::LoadFile::parse(a->toXml());
    QVERIFY(b);
    QCOMPARE(b->appendixXml.count(u"<shot "_s), a->appendixXml.count(u"<shot "_s));
    QCOMPARE(b->appendixXml.count(u"<charge "_s), 2);
}

void CoreTest::measurementReadsTheOriginalsBlock()
{
    const auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/measurements.grtload"));
    QVERIFY(lf);
    const auto m = csr::readMeasurement(lf->appendixXml);
    QVERIFY(m);
    QCOMPARE(m->title, u"MEASUREMENTS"_s);
    QCOMPARE(m->charges.size(), std::size_t{2});
    QCOMPARE(m->charges[0].name, u"Charge 1"_s);
    QCOMPARE(m->charges[0].note, u"EXAMPLE ONLY! DO NOT USE THIS LOAD"_s);
    QCOMPARE(m->charges[0].charge_g(), 2.462358579991);
    QCOMPARE(m->charges[0].shots.size(), std::size_t{4});
    QCOMPARE(m->charges[1].shots.size(), std::size_t{5});
    QCOMPARE(m->charges[0].shots[0].velocity_ms, 844.60080000000607);
    QVERIFY(!csr::readMeasurement(u"<note index=\"1\" title=\"x\" />"_s));
}

void CoreTest::measurementWritesBackWithoutLosingData()
{
    // a block like the original writes it, with a pressure trace inside a charge and a note before it
    const QString appendix = uR"(<note index="1" title="N" text="hello%20world" />
<Measurement index="2" showinreport="false" title="Measurement%20MagnetoSpeed">
  <charge name="168.00%20grain" showinreport="true" expanded="true" note="PT%20II" value="0.003175146589988" menu="" source="PressureTrace" sourceoptions="%7B%7D">
    <shot name="" velocity="814.73040000000583" pressure="3614.8908349318885" />
    <shot name="" velocity="815.34" pressure="3500.05" />
    <PressureTraceFile name="a.ptc" type="ptc" overlayidx="-1"><property name="Barrel" type="string" value="24 inch" /></PressureTraceFile>
  </charge>
</Measurement>)"_s;
    auto m = csr::readMeasurement(appendix);
    QVERIFY(m);
    QCOMPARE(m->charges[0].shots[0].pressure_bar, 3614.8908349318885);
    m->charges[0].shots.push_back({.velocity_ms = 820.0});
    m->charges[0].note = u"edited note"_s;
    m->charges.push_back(csr::MeasuredCharge::create(u"Charge 2"_s, 3.3));
    const QString written = csr::writeMeasurement(appendix, *m);
    QVERIFY(written.contains(u"hello%20world"_s));       // the note block is untouched
    QVERIFY(written.contains(u"<PressureTraceFile"_s));  // so is the pressure trace
    QVERIFY(written.contains(u"value=\"24 inch\""_s));
    QVERIFY(written.contains(u"source=\"PressureTrace\""_s));  // and the attributes this program does not edit
    QVERIFY(written.contains(u"showinreport=\"false\""_s));
    QCOMPARE(written.count(u"<Measurement"_s), 1);
    const auto back = csr::readMeasurement(written);
    QVERIFY(back);
    QCOMPARE(back->title, u"Measurement MagnetoSpeed"_s);
    QCOMPARE(back->charges.size(), std::size_t{2});
    QCOMPARE(back->charges[0].shots.size(), std::size_t{3});
    QCOMPARE(back->charges[0].shots[0].velocity_ms, 814.73040000000583);
    QCOMPARE(back->charges[0].note, u"edited note"_s);
    QCOMPARE(back->charges[1].charge_g(), 3.3);
    QCOMPARE(back->charges[0].extraXml.count(u"<property"_s), 1);

    // a load without measurements gets a new block with the next free tab index; the file stays readable
    csr::Measurement fresh{.title = u"MEASUREMENTS"_s, .charges = {csr::MeasuredCharge::create(u"A"_s, 2.5)}, .attributes = {}};
    const QString added = csr::writeMeasurement(u"<note index=\"1\" title=\"N\" />"_s, fresh);
    QVERIFY(added.contains(u"<Measurement index=\"2\""_s));
    QVERIFY(added.contains(u"<note"_s));
    auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(lf);
    lf->appendixXml = csr::writeMeasurement(lf->appendixXml, fresh);
    const auto reread = csr::LoadFile::parse(lf->toXml());
    QVERIFY(reread);
    const auto again = csr::readMeasurement(reread->appendixXml);
    QVERIFY(again);
    QCOMPARE(again->charges.size(), std::size_t{1});
    QCOMPARE(again->charges[0].charge_g(), 2.5);
}

void CoreTest::measurementSeveralBlocks()
{
    const QString appendix = uR"(<note index="1" title="N" text="hello" />
<Measurement index="2" showinreport="true" title="Session%201">
  <charge name="A" value="0.0025" note=""><shot name="" velocity="800" pressure="0" /></charge>
</Measurement>
<Measurement index="3" showinreport="false" title="Session%202">
  <charge name="B" value="0.0026" note=""><shot name="" velocity="820" pressure="0" /></charge>
</Measurement>)"_s;
    auto series = csr::readMeasurements(appendix);
    QCOMPARE(series.size(), std::size_t{2});
    QCOMPARE(series[1].title, u"Session 2"_s);
    QCOMPARE(series[1].charges[0].name, u"B"_s);
    QCOMPARE(csr::readMeasurement(appendix)->title, u"Session 1"_s);  // the first-block API still works

    // the second block is edited, the first stays, a third is added with the next free index
    series[1].charges[0].shots.push_back({.velocity_ms = 822.0});
    series.push_back({.title = u"Session 3"_s, .charges = {csr::MeasuredCharge::create(u"C"_s, 2.7)}, .attributes = {}});
    QString written = csr::writeMeasurements(appendix, series);
    QVERIFY(written.contains(u"hello"_s));
    QCOMPARE(written.count(u"<Measurement"_s), 3);
    QVERIFY(written.contains(u"<Measurement index=\"4\""_s));
    QVERIFY(written.contains(u"showinreport=\"false\""_s));
    const auto back = csr::readMeasurements(written);
    QCOMPARE(back.size(), std::size_t{3});
    QCOMPARE(back[1].charges[0].shots.size(), std::size_t{2});
    QCOMPARE(back[2].charges[0].charge_g(), 2.7);

    // removing a series removes its block; replacing only the first keeps the others
    series.erase(series.begin());
    written = csr::writeMeasurements(appendix, std::span<const csr::Measurement>(series).first(1));
    QCOMPARE(written.count(u"<Measurement"_s), 1);
    QCOMPARE(csr::readMeasurements(written)[0].title, u"Session 2"_s);
    csr::Measurement first = *csr::readMeasurement(appendix);
    first.title = u"Renamed"_s;
    const auto kept = csr::readMeasurements(csr::writeMeasurement(appendix, first));
    QCOMPARE(kept.size(), std::size_t{2});
    QCOMPARE(kept[0].title, u"Renamed"_s);
    QCOMPARE(kept[1].title, u"Session 2"_s);
}

// The powder search finds the largest charge within the limits, for every solver profile.
void CoreTest::powderSearchFindsTheCharge()
{
    namespace ps = csr::powdersearch;
    QTemporaryDir dir;
    csr::Database::setProjectDataLocation(QStringLiteral(CSR_SOURCE_DIR "/data"));
    csr::setPhysicalBurnFile(QStringLiteral(CSR_SOURCE_DIR "/data/physical/propellants.json"));
    const auto restore = qScopeGuard(
        []
        {
            csr::Database::setProjectDataLocation(u":/data"_s);
            csr::setPhysicalBurnFile(u":/data/physical/propellants.json"_s);
        });
    csr::Database db;
    QVERIFY(db.open({}, dir.filePath(u"own.db"_s)));
    const auto candidates = ps::candidates(db, true);
    QVERIFY(candidates.size() > 50);
    const auto n150 = std::ranges::find_if(candidates, [](const ps::Candidate &c) { return c.name == u"N150"; });
    QVERIFY(n150 != candidates.end());
    QCOMPARE(std::ranges::count_if(candidates, [](const ps::Candidate &c) { return c.name == u"N150"; }), 1);
    QVERIFY(n150->Brp > 0.0);
    const auto record = db.record(csr::Table::Propellant, n150->id);
    QVERIFY(record);
    const auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(lf);

    for (const auto profile : {csr::CalibrationProfile::Physical, csr::CalibrationProfile::Original})
    {
        const csr::Calibration cal = csr::calibrationFor(profile);
        // simulated the way a load with that powder and charge is
        const auto simulated = [&](double charge_g)
        {
            csr::LoadFile load = *lf;
            csr::applyPropellant(load, *record);
            load.propellant.set(u"mc", charge_g);
            return csr::simulate(csr::SimInput::fromLoad(load), cal);
        };
        const double step = 0.01 * csr::kGrainToGram;

        const ps::Target pressure{.maxPressure_bar = 3000.0, .minLoadRatio = 0.0, .maxLoadRatio = 1.2};
        const auto p = ps::search(*lf, *record, pressure, cal);
        QVERIFY2(p, qPrintable(u"profile %1"_s.arg(static_cast<int>(profile))));
        QVERIFY(p->physicalValues);
        QCOMPARE(p->limit, ps::Limit::Pressure);
        QVERIFY(p->result.maxPressure_bar <= 3000.0);
        QCOMPARE_LT(std::abs(simulated(p->charge_g).maxPressure_bar - p->result.maxPressure_bar), 1e-6);
        QVERIFY(simulated(p->charge_g + 3 * step).maxPressure_bar > 3000.0);  // no larger charge would do
        const double steps = p->charge_g / step;
        QCOMPARE_LT(std::abs(steps - std::round(steps)), 1e-6);

        // a velocity target below that: reached, with less charge
        const double v = p->result.muzzleVelocity_ms - 40.0;
        ps::Target velocity = pressure;
        velocity.velocity_ms = v;
        const auto w = ps::search(*lf, *record, velocity, cal);
        QVERIFY(w);
        QCOMPARE(w->limit, ps::Limit::Velocity);
        QVERIFY(w->charge_g < p->charge_g);
        QCOMPARE_LT(std::abs(w->result.muzzleVelocity_ms - v), 1.0);
        // out of reach within the pressure
        velocity.velocity_ms = p->result.muzzleVelocity_ms + 40.0;
        QVERIFY(!ps::search(*lf, *record, velocity, cal));

        // a full case as the limit, and the filters
        ps::Target ratio = pressure;
        ratio.maxLoadRatio = 0.5;
        const auto r = ps::search(*lf, *record, ratio, cal);
        QVERIFY(r);
        QCOMPARE(r->limit, ps::Limit::LoadRatio);
        QCOMPARE_LT(std::abs(r->result.loadRatio - 0.5), 0.001);
        ratio.minLoadRatio = 0.51;
        QVERIFY(!ps::search(*lf, *record, ratio, cal));
        ps::Target burnt = pressure;
        burnt.minBurnt = p->result.burntFraction + 0.01;
        QVERIFY(!ps::search(*lf, *record, burnt, cal));
        QVERIFY(!ps::search(*lf, *record, ps::Target{}, cal));
    }
}

// Caldwell, ProChrono, FX Connect, Athlon Rangecraft, PressureTrace II and GRTrace (own sample data in the layouts of those files).
void CoreTest::chronographFilesOfOtherMakers()
{
    QString error;
    const auto near = [](double a, double b) { return std::abs(a - b) < 1e-6; };

    // Caldwell: a table header per series, AVG ends it, readings of 100 or less are false triggers
    const auto c =
        csr::readChronograph("\"#\",\"FPS\",\"Time\"\r\n\"1\",\"2700\",\"10:01\"\r\n\"2\",\"55\",\"10:02\"\r\n\"3\",\"2710\",\"10:03\"\r\n"
                             "\"AVG\",\"2705\",\"\"\r\n\"SD\",\"5\",\"\"\r\n\r\n\"#\",\"MPS\",\"Time\"\r\n\"1\",\"820.5\",\"10:11\"\r\n",
                             &error);
    QVERIFY2(c, qPrintable(error));
    QCOMPARE(c->format, csr::ChronographFormat::Caldwell);
    QCOMPARE(c->series.size(), std::size_t{2});
    QCOMPARE(c->series[0].shots.size(), std::size_t{2});
    QVERIFY(near(c->series[0].shots[1].velocity_ms, 2710 * 0.3048));
    QCOMPARE(c->series[1].velocities_ms(), std::vector<double>{820.5});
    QVERIFY(!c->unitUnknown);

    // ProChrono: no velocity unit in the file
    auto p = csr::readChronograph("name,Load A\r\n\r\nShot List,Index,velocity,Temperature,Pressure,Weight,Energy,PF,Note\r\n"
                                  ",1,1000,20,1013,124,0,0,first\r\n,2,1010,20,1013,124,0,0,\r\n",
                                  &error);
    QVERIFY2(p, qPrintable(error));
    QCOMPARE(p->format, csr::ChronographFormat::ProChrono);
    QVERIFY(p->unitUnknown);
    QCOMPARE(p->series[0].name, u"Load A"_s);
    QCOMPARE(p->series[0].shots[0].name, u"first"_s);
    QVERIFY(near(p->series[0].shots[1].velocity_ms, 1010 * 0.3048));
    csr::velocitiesAreMetric(*p);
    QVERIFY(near(p->series[0].shots[1].velocity_ms, 1010));
    csr::velocitiesAreMetric(*p);  // only once
    QVERIFY(near(p->series[0].shots[1].velocity_ms, 1010));

    // FX Connect: columns by name, either separator, mixed strings, excluded shots
    for (const char separator : {',', ';'})
    {
        QByteArray fx =
            "string_id|string|ammo|shot|fps|mps|excluded|exclude_reason|notes\n"
            "7|A|\"Bullet \"\"X\"\"\"|1|900|274.5|no||\n8|B|Other|1|910||no||\n7|A|\"Bullet \"\"X\"\"\"|2|905|276|yes|flyer|wind\n";
        const auto f = csr::readChronograph(fx.replace('|', separator), &error);
        QVERIFY2(f, qPrintable(error));
        QCOMPARE(f->format, csr::ChronographFormat::FxChronograph);
        QCOMPARE(f->series.size(), std::size_t{2});
        QCOMPARE(f->series[0].name, u"Bullet \"X\", A"_s);
        QCOMPARE(f->series[0].velocities_ms(), (std::vector<double>{274.5, 276.0}));
        QVERIFY(!f->series[0].shots[0].ignored);
        QVERIFY(f->series[0].shots[1].ignored);
        QCOMPARE(f->series[0].shots[1].name, u"flyer, wind"_s);
        QVERIFY(near(f->series[1].shots[0].velocity_ms, 910 * 0.3048));
    }

    // Athlon Rangecraft workbook: title above the labels, remark in the last column, statistics below are not shots
    QFile athlon(QStringLiteral(CSR_FIXTURE_DIR "/athlon-rangecraft.xlsx"));
    QVERIFY(athlon.open(QIODevice::ReadOnly));
    const auto a = csr::readChronograph(athlon.readAll(), &error);
    QVERIFY2(a, qPrintable(error));
    QCOMPARE(a->format, csr::ChronographFormat::Athlon);
    QCOMPARE(a->series.size(), std::size_t{1});
    QCOMPARE(a->series[0].name, u"Test load 42 gr"_s);
    QCOMPARE(a->series[0].shots.size(), std::size_t{3});
    QVERIFY(near(a->series[0].shots[0].velocity_ms, 2650.5 * 0.3048));
    QCOMPARE(a->series[0].shots[2].name, u"cold barrel"_s);

    // PressureTrace II: velocity and peak pressure per shot, a shot without either is dropped, nothing after [End Data]
    const auto t =
        csr::readChronograph("[Header]\r\nBarrel = Test barrel\r\nBullet Weight = 168\r\nShot Number = 1\r\nPeak Pressure = 58000\r\n"
                             "Muzzle Velocity = 2650\r\n0,1,2\r\nShot Number = 2\r\nPeak Pressure = 0\r\nMuzzle Velocity = 0\r\n"
                             "Shot Number = 3\r\nPeak Pressure = 59000\r\n[End Data]\r\nShot Number = 9\r\nPeak Pressure = 1000\r\n",
                             &error);
    QVERIFY2(t, qPrintable(error));
    QCOMPARE(t->format, csr::ChronographFormat::PressureTrace);
    QCOMPARE(t->series[0].name, u"Test barrel"_s);
    QCOMPARE(t->series[0].shots.size(), std::size_t{2});
    QVERIFY(near(t->series[0].shots[0].velocity_ms, 2650 * 0.3048));
    QVERIFY(std::abs(t->series[0].shots[0].pressure_bar - 3998.96) < 0.01);
    QCOMPARE(t->series[0].shots[1].velocity_ms, 0.0);
    QVERIFY(!t->series[0].charge_g);

    // GRTrace: a series per charge, which the file knows
    const auto g = csr::readChronograph(R"({"Traces":[
        {"Name":"Load%201","PowderCharge":"42.0","Velocity":"800.5","pmax_bar":"3500"},
        {"Name":"Load%201","PowderCharge":"42.0","Velocity":"803","pmax_bar":"3550"},
        {"Name":"Load%202","PowderCharge":"42.5","Velocity":"810","pmax_bar":"nan"},
        {"Name":"empty","PowderCharge":"43","Velocity":"","pmax_bar":""}]})",
                                        &error);
    QVERIFY2(g, qPrintable(error));
    QCOMPARE(g->format, csr::ChronographFormat::GRTrace);
    QCOMPARE(g->series.size(), std::size_t{2});
    QCOMPARE(g->series[0].name, u"Load 1"_s);
    QCOMPARE(g->series[0].shots[1].pressure_bar, 3550.0);
    QVERIFY(g->series[0].charge_g && near(*g->series[0].charge_g, 42.0 * csr::kGrainToGram));
    QCOMPARE(g->series[1].shots[0].pressure_bar, 0.0);

    // known layouts without a shot, and foreign files, are refused with a message
    for (const char *bad : {"\"#\",\"FPS\",\"Time\"\r\n", R"({"Traces":[]})", R"({"other":1})", "a,b,c\r\n1,2,3\r\n"})
    {
        error.clear();
        QVERIFY2(!csr::readChronograph(bad, &error), bad);
        QVERIFY(!error.isEmpty());
    }
}

void CoreTest::chronographFiles()
{
    const QByteArray ms = "Series,15, Shots:,3\r\nMin,2721, Max,2770  \r\nAvg,2746 ,S-D,10.1  \r\nES ,  49\r\n\r\n"
                          "Series,Shot,Speed   \r\n15, 1, 2721, ft/s   \r\n15, 2, 2722, ft/s   \r\n15, 3, 2745, ft/s   \r\n"
                          "----,----,----,---- \r\n\r\nSeries,16, Shots:,2\r\nSeries,Shot,Speed\r\n16, 1, 830.5, m/s\r\n16, 2, 0, m/s\r\n";
    QString error;
    const auto m = csr::readChronograph(ms, &error);
    QVERIFY2(m, qPrintable(error));
    QCOMPARE(m->format, csr::ChronographFormat::MagnetoSpeed);
    QCOMPARE(m->series.size(), std::size_t{2});
    QCOMPARE(m->series[0].name, u"Series 15"_s);
    QCOMPARE(m->series[0].velocities_ms().size(), std::size_t{3});
    QCOMPARE_LT(std::abs(m->series[0].velocities_ms()[0] - 2721 * 0.3048), 1e-9);
    QCOMPARE(m->series[1].velocities_ms(), std::vector<double>{830.5});  // a 0 is a missed shot

    // the Labradar report: NUL padded lines, V0 column, unit from the header
    static constexpr char kLabradar[] =
        "sep=;\r\nDevice ID;LBR-1;;\0   \r\n\0Series No;0003;;\0  \r\n\0Units velocity;fps;;\0  \r\n\0\r\n"
        "Shot ID;V0;V1;V2;Ke0\r\n0001;2755;2754;2752;2393;\r\n0002;;2752;2751;;\r\n0003;2754;2753;2751;2391;\r\n";
    const auto l = csr::readChronograph(QByteArray(kLabradar, sizeof kLabradar - 1), &error);
    QVERIFY2(l, qPrintable(error));
    QCOMPARE(l->format, csr::ChronographFormat::Labradar);
    QCOMPARE(l->series.size(), std::size_t{1});
    QCOMPARE(l->series[0].name, u"SR0003"_s);
    QCOMPARE(l->series[0].velocities_ms().size(), std::size_t{2});
    QCOMPARE_LT(std::abs(l->series[0].velocities_ms()[1] - 2754 * 0.3048), 1e-9);

    // the Labradar LX, two variants of the same series: "Series13.csv" with ';' (named series, unit in the row below the table header)
    // and with ',' ("Shot Number", "V0.00m", degree sign in UTF-8); neither has a "Units velocity" line
    static const QByteArray kLabradarLxSemicolon =
        "sep=;\r\nDevice ID;Labradar;;\r\n\r\n"
        "Series No;013 G11 7,5x55 42gr N150 L6=75,8 Hornady HPBT168;;\r\nTotal number of shots;0011;;\r\n\r\n"
        "Projectile Weight;168.00;grain;\r\nTemperature;15.00;degC;\r\n\r\n"
        "Stats - Average;760.57;m/s;\r\nStats - Max;762.25;m/s;\r\nStats - Min;758.11;m/s;\r\n\r\n"
        "Shot ID;V0;V9.00m;Ke0;Ke9.00m;PF9.00m;BC G1;BC G7;Date;Time\r\n;m/s;m/s;j;j;\r\n"
        "0001;761.86;756.58;3159.33;3115.73;417.01;0.507;0.255;2026-10-20;18:07;\r\n"
        "0002;760.85;755.24;3151.00;3104.64;416.27;0.476;0.240;2026-10-20;18:07;\r\n"
        "0003;762.25;757.65;3162.55;3124.49;417.60;0.581;0.293;2026-10-20;18:11;\r\n"
        "0004;760.33;756.18;3146.64;3112.41;416.79;0.644;0.324;2026-10-20;18:12;\r\n"
        "0005;761.06;756.51;3152.72;3115.12;416.97;0.587;0.296;2026-10-20;18:12;\r\n"
        "0006;758.59;753.64;3132.30;3091.50;415.39;0.538;0.271;2026-10-20;18:13;\r\n"
        "0007;759.12;754.98;3136.67;3102.53;416.13;0.644;0.324;2026-10-20;18:13;\r\n"
        "0008;760.82;755.66;3150.74;3108.11;416.50;0.517;0.261;2026-10-20;18:15;\r\n"
        "0009;758.11;754.67;3128.28;3099.99;415.96;0.776;0.391;2026-10-20;18:15;\r\n"
        "0010;761.65;756.83;3157.63;3117.78;417.15;0.554;0.279;2026-10-20;18:16;\r\n"
        "0011;761.59;756.61;3157.08;3115.97;417.03;0.538;0.271;2026-10-20;18:17;\r\n";
    static const QByteArray kLabradarLxComma = "Device ID,LLXA001Y6HF\r\n\r\nSeries Number,13\r\nShot Count,11\r\n\r\nMode,Standard\r\n\r\n"
                                               "Caliber,0.308,in\r\nProjectile Weight,168.000,gr\r\n"
                                               "Temperature,15.0,\xC2\xB0"
                                               "C\r\nStation Pressure,1020.3,mbar\r\n\r\n"
                                               "Stats - Average,760.57,m/s\r\nStats - Max,762.25,m/s\r\nStats - Min,758.11,m/s\r\n\r\n"
                                               "Shot Number,V0.00m,V9.00m,KE9.00m,PF9.00m,BC G1,BC G7,Date,Time\r\n,m/s,m/s,J,,,,\r\n"
                                               "1,761.86,756.58,3115.73,417.01,0.507,0.255,2026-10-20,18:07:20\r\n"
                                               "2,760.85,755.24,3104.64,416.27,0.476,0.240,2026-10-20,18:07:40\r\n"
                                               "3,762.25,757.65,3124.49,417.60,0.581,0.293,2026-10-20,18:11:37\r\n"
                                               "4,760.33,756.18,3112.41,416.79,0.644,0.324,2026-10-20,18:12:11\r\n"
                                               "5,761.06,756.51,3115.12,416.97,0.587,0.296,2026-10-20,18:12:33\r\n"
                                               "6,758.59,753.64,3091.50,415.39,0.538,0.271,2026-10-20,18:13:11\r\n"
                                               "7,759.12,754.98,3102.53,416.13,0.644,0.324,2026-10-20,18:13:29\r\n"
                                               "8,760.82,755.66,3108.11,416.50,0.517,0.261,2026-10-20,18:15:13\r\n"
                                               "9,758.11,754.67,3099.99,415.96,0.776,0.391,2026-10-20,18:15:44\r\n"
                                               "10,761.65,756.83,3117.78,417.15,0.554,0.279,2026-10-20,18:16:25\r\n"
                                               "11,761.59,756.61,3115.97,417.03,0.538,0.271,2026-10-20,18:17:12\r\n";
    const std::vector<double> lxVelocities{761.86, 760.85, 762.25, 760.33, 761.06, 758.59, 759.12, 760.82, 758.11, 761.65, 761.59};  // m/s
    const auto checkLx = [&](const QByteArray &data, const QString &name)
    {
        const auto lx = csr::readChronograph(data, &error);
        QVERIFY2(lx, qPrintable(error));
        QCOMPARE(lx->format, csr::ChronographFormat::Labradar);
        QCOMPARE(lx->series.size(), std::size_t{1});
        QCOMPARE(lx->series[0].name, name);
        QCOMPARE(lx->series[0].velocities_ms().size(), lxVelocities.size());
        for (std::size_t i = 0; i < lxVelocities.size(); ++i)
            QCOMPARE_LT(std::abs(lx->series[0].velocities_ms()[i] - lxVelocities[i]), 1e-9);
    };
    checkLx(kLabradarLxSemicolon, u"013 G11 7,5x55 42gr N150 L6=75,8 Hornady HPBT168"_s);  // a name given by the shooter has no "SR" prefix
    checkLx(kLabradarLxComma, u"SR13"_s);
    // a Labradar LX file with neither a "Units velocity" line nor a unit row below the table header (and duplicate "V-1.00" columns): the
    // unit is the one of the "Stats - " lines
    static const QByteArray kLabradarLxNoUnitRow =
        "sep=;\r\nDevice ID;Labradar;;\r\n\r\nSeries No;45Auto Custom200 5,4 N320;;\r\nTotal number of shots;0005;;\r\n\r\n"
        "Projectile Weight;0;grain;\r\nTemperature;7.00;degC;\r\n\r\n"
        "Stats - Average;251.26;m/s;\r\nStats - Max;268.73;m/s;\r\nStats - Min;235.66;m/s;\r\n\r\n"
        "Shot ID;V0;V9.00;V-1.00;V-1.00;V-1.00;V-1.00;Ke0;Ke9.00;Ke-1.00;Ke-1.00;Ke-1.00;Ke-1.00;PF9.00;Proj. Weight;Date;Time\r\n"
        "0001;255.87;251.29;-1.00;-1.00;-1.00;-1.00;424.23;409.19;0.01;0.01;0.01;0.01;164.89;200.00;2026-11-12;18:10;\r\n"
        "0002;266.58;261.72;-1.00;-1.00;-1.00;-1.00;460.48;443.84;0.01;0.01;0.01;0.01;171.73;200.00;2026-11-12;18:11;\r\n"
        "0003;253.21;248.60;-1.00;-1.00;-1.00;-1.00;415.46;400.46;0.01;0.01;0.01;0.01;163.12;200.00;2026-11-12;18:11;\r\n"
        "0004;246.80;242.55;-1.00;-1.00;-1.00;-1.00;394.70;381.20;0.01;0.01;0.01;0.01;159.15;200.00;2026-11-12;18:11;\r\n"
        "0005;235.66;232.07;-1.00;-1.00;-1.00;-1.00;359.88;348.97;0.01;0.01;0.01;0.01;152.27;200.00;2026-11-12;18:12;\r\n";
    const auto nu = csr::readChronograph(kLabradarLxNoUnitRow, &error);
    QVERIFY2(nu, qPrintable(error));
    QCOMPARE(nu->format, csr::ChronographFormat::Labradar);
    QCOMPARE(nu->series.size(), std::size_t{1});
    QCOMPARE(nu->series[0].name, u"45Auto Custom200 5,4 N320"_s);
    QCOMPARE(nu->series[0].velocities_ms(), (std::vector<double>{255.87, 266.58, 253.21, 246.80, 235.66}));
    // ... converted from ft/s ...
    QByteArray feet = kLabradarLxNoUnitRow;
    feet.replace("m/s", "ft/s");
    const auto nf = csr::readChronograph(feet, &error);
    QVERIFY2(nf, qPrintable(error));
    const std::vector<double> feetVelocities{255.87, 266.58, 253.21, 246.80, 235.66};
    QCOMPARE(nf->series[0].velocities_ms().size(), feetVelocities.size());
    for (std::size_t i = 0; i < feetVelocities.size(); ++i)
        QCOMPARE_LT(std::abs(nf->series[0].velocities_ms()[i] - feetVelocities[i] * 0.3048), 1e-9);
    // ... taken from the last field of a "Stats - " line whose value has a decimal comma (',' file without the unit row) ...
    QByteArray commaStats = kLabradarLxComma;
    commaStats.replace("\r\n,m/s,m/s,J,,,,\r\n", "\r\n").replace("760.57,m/s", "760,57,m/s").replace("762.25,m/s", "762,25,m/s");
    commaStats.replace("758.11,m/s", "758,11,m/s");
    QVERIFY(!commaStats.contains(",m/s,m/s"));
    checkLx(commaStats, u"SR13"_s);
    // ... a "Stats - " line of another quantity does not give the unit ...
    QByteArray otherStats = kLabradarLxNoUnitRow;
    otherStats.replace("Stats - Average;251.26;m/s;", "Stats - Energy;2.1;km/h;").replace("m/s", "");
    error.clear();
    QVERIFY(!csr::readChronograph(otherStats, &error));
    QCOMPARE(error, u"The velocity unit of the file is unknown."_s);
    // ... and without any unit at all the file is refused
    QByteArray noUnit = kLabradarLxNoUnitRow;
    noUnit.replace("m/s", "");
    error.clear();
    QVERIFY(!csr::readChronograph(noUnit, &error));
    QCOMPARE(error, u"The velocity unit of the file is unknown."_s);

    // without the V0 column there is nothing to read: an error, not a hang in the header
    QVERIFY(!csr::readChronograph("Series Number,13\r\nShot Number,V9.00m\r\n,m/s\r\n1,756.58\r\n", &error));
    QVERIFY(!error.isEmpty());

    // the Garmin Xero: the app's CSV (unit from the header, notes may contain commas) and the device's FIT file
    QFile xeroCsv(QStringLiteral(CSR_FIXTURE_DIR "/xero/garmin-xero.csv"));
    QVERIFY(xeroCsv.open(QIODevice::ReadOnly));
    const auto xc = csr::readChronograph(xeroCsv.readAll(), &error);
    QVERIFY2(xc, qPrintable(error));
    QCOMPARE(xc->format, csr::ChronographFormat::GarminXero);
    QCOMPARE(xc->series.size(), std::size_t{1});
    QCOMPARE(xc->series[0].name, u"Rifle Cartridge, 150,0 gr"_s);
    QCOMPARE(xc->series[0].velocities_ms().size(), std::size_t{3});
    QCOMPARE_LT(std::abs(xc->series[0].velocities_ms()[1] - 2670.3 * 0.3048), 1e-9);

    QFile xeroFit(QStringLiteral(CSR_FIXTURE_DIR "/xero/garmin-xero.fit"));
    QVERIFY(xeroFit.open(QIODevice::ReadOnly));
    const QByteArray fit = xeroFit.readAll();
    const auto xf = csr::readChronograph(fit, &error);
    QVERIFY2(xf, qPrintable(error));
    QCOMPARE(xf->format, csr::ChronographFormat::GarminXero);
    QCOMPARE(xf->series.size(), std::size_t{1});
    QVERIFY(xf->series[0].name.startsWith(u"Xero "_s));
    QCOMPARE(xf->series[0].velocities_ms(), (std::vector<double>{812.345, 815.2, 809.8, 811.0, 813.6}));  // the 0 is a missed shot
    // a cut-off or foreign FIT file is refused, not misread
    QVERIFY(!csr::readChronograph(fit.left(fit.size() - 20), &error));
    QVERIFY(!error.isEmpty());
    QByteArray activity = fit;
    activity[14 + 21 + 1] = 4;  // file id type (after the 14-byte header, the 21-byte definition and the record header): activity
    QVERIFY(!csr::readChronograph(activity, &error));

    // files of the Xero app and of the device from other users (xero/README.md): shot counts and first values
    const auto readFixture = [&](const char *name) -> std::optional<csr::ChronographFile>
    {
        QFile f(QStringLiteral(CSR_FIXTURE_DIR "/xero/") + QLatin1String(name));
        return f.open(QIODevice::ReadOnly) ? csr::readChronograph(f.readAll(), &error) : std::nullopt;
    };
    struct Expected
    {
        const char *file;
        std::size_t shots;
        double first_ms;
    };
    for (const Expected &e : {Expected{"06-18-2024_15-47-11.fit", 10, 265.391}, Expected{"06-18-2024_15-50-06.fit", 15, 286.795},
                              Expected{"06-18-2024_15-56-35.fit", 22, 384.820}, Expected{"08-10-2026_10-44-31.fit", 5, 980.278},
                              Expected{"Hornady_VMAX_64gr__2024-10-04_18-41-13.csv", 4, 696.7},  // German app, quoted decimal commas
                              Expected{"Shotview_a.csv", 10, 488.3}, Expected{"Shotview_i_de.csv", 4, 924.3},
                              Expected{"Shotview_i.csv", 19, 2808.2 * 0.3048}})  // fps
    {
        const auto x = readFixture(e.file);
        QVERIFY2(x, e.file);
        QCOMPARE(x->format, csr::ChronographFormat::GarminXero);
        QCOMPARE(x->series.size(), std::size_t{1});
        QCOMPARE_EQ(x->series[0].velocities_ms().size(), e.shots);
        QCOMPARE_LT(std::abs(x->series[0].velocities_ms().front() - e.first_ms), 1e-6);
    }
    QCOMPARE(readFixture("Shotview_a.csv")->series[0].name, u"Marlin,.357, 15,3grs W296, 158,0 gr"_s);
    QVERIFY(!readFixture("broken.fit"));

    // the Excel workbook of the Garmin app: one series per sheet (session)
    const auto xlsx = readFixture("Shotview_sessions.xlsx");
    QVERIFY2(xlsx, qPrintable(error));
    QCOMPARE(xlsx->format, csr::ChronographFormat::GarminXero);
    QCOMPARE(xlsx->series.size(), std::size_t{3});
    QCOMPARE(xlsx->series[0].name, u"Rifle session started at 11:45, 2026-10-31"_s);
    QCOMPARE(xlsx->series[0].velocities_ms().size(), std::size_t{18});
    QCOMPARE(xlsx->series[0].velocities_ms().front(), 807.2);
    QCOMPARE(xlsx->series[0].velocities_ms().back(), 805.2);
    QCOMPARE(xlsx->series[1].velocities_ms().front(), 806.5);
    QCOMPARE(xlsx->series[2].velocities_ms().size(), std::size_t{18});
    QCOMPARE(xlsx->series[2].velocities_ms().back(), 802.0);
    {
        QFile f(QStringLiteral(CSR_FIXTURE_DIR "/xero/Shotview_sessions.xlsx"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray zip = f.readAll();
        QVERIFY(!csr::readChronograph(zip.left(zip.size() / 2), &error));  // cut off: refused
        QVERIFY(!csr::readChronograph(QByteArray("PK\x03\x04 not an archive"), &error));
    }

    QVERIFY(!csr::readChronograph("a,b,c\n1,2,3\n", &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(!csr::readChronograph("Series,1, Shots:,0\r\n", &error));
}

void CoreTest::loggingFiltersByLevel()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(u"test.log"_s);
    const csr::log::Config before = csr::log::config();
    csr::log::setConfig({.level = csr::log::Level::Warn, .console = false, .file = true, .path = path});
    LOG_Debug() << "hidden debug";
    LOG_Info() << "hidden info";
    LOG_Warn() << "shown" << u"warning"_s << 42;
    LOG_Error() << "shown error";
    csr::log::setConfig({.level = csr::log::Level::Off, .console = false, .file = true, .path = path});
    LOG_Error() << "off: not written";
    csr::log::setConfig({.level = csr::log::Level::Debug, .console = false, .file = true, .path = path});
    LOG_Debug() << "now visible";
    QCOMPARE(csr::log::activePath(), path);

    QFile f(path);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QString text = QString::fromUtf8(f.readAll());
    QVERIFY(!text.contains(u"hidden"_s));
    QVERIFY(!text.contains(u"not written"_s));
    QVERIFY(text.contains(u"[WARN ]"_s));
    QVERIFY(text.contains(u"shown warning 42"_s));  // QString without quotes
    QVERIFY(text.contains(u"[ERROR]"_s));
    QVERIFY(text.contains(u"[DEBUG]"_s));
    QVERIFY(text.contains(u"tst_core.cpp:"_s));
    QCOMPARE(text.count(u'\n'), 3);

    QCOMPARE(csr::log::levelFromName(u"warning"_s), csr::log::Level::Warn);
    QCOMPARE(csr::log::levelFromName(u"WARN"_s), csr::log::Level::Warn);
    QVERIFY(!csr::log::levelFromName(u"loud"_s));
    csr::log::clearFile();
    QVERIFY(!QFile::exists(path));
    csr::log::setConfig(before);
}

void CoreTest::databaseImages()
{
    QTemporaryDir dir;
    csr::Database db;
    QVERIFY(db.open({}, dir.filePath(u"own.db"_s)));
    QVERIFY(!db.image(u"nope"_s));
    QSqlQuery q(db.handle());
    q.prepare(u"INSERT INTO main.image (uuid, name, descr, scale, scaleunit, data, cdate, cby, type, mode, status, geloescht) "
              "VALUES (?, 'grain.png', '', 29.5, 'px/mm', ?, '', '', 'png', '', '', ?)"_s);
    const QByteArray bytes("not really a picture");
    q.addBindValue(u"abc"_s);
    q.addBindValue(QString::fromLatin1(bytes.toBase64()));
    q.addBindValue(0);
    QVERIFY2(q.exec(), qPrintable(q.lastError().text()));
    const auto img = db.image(u"abc"_s);
    QVERIFY(img);
    QCOMPARE(img->name, u"grain.png"_s);
    QCOMPARE(img->scale, 29.5);
    QCOMPARE(img->scaleUnit, u"px/mm"_s);
    QCOMPARE(img->data, bytes);  // decoded from base64
    QVERIFY(!db.image({}));
}

void CoreTest::ownRecordsKeepTheirPhotos()
{
    REQUIRE_PLAIN_DB();
    QTemporaryDir dir;
    const QString own = dir.filePath(u"own.db"_s);
    QString uuid, detail;
    {
        csr::Database db;
        QVERIFY(db.open(QStringLiteral(CSR_SOURCE_DIR "/tools/GordonsReloadingTool.plain.db"), own));
        QSqlQuery q(db.handle());
        QVERIFY(
            q.exec(u"SELECT id FROM propellant WHERE imageUuid != '' AND imageDetailUuid != '' AND geloescht = 0 ORDER BY id LIMIT 1"_s) &&
            q.next());
        const auto record = db.record(csr::Table::Propellant, q.value(0).toInt());
        QVERIFY(record);
        uuid = record->value(u"imageUuid"_s).toString();
        detail = record->value(u"imageDetailUuid"_s).toString();
        QVERIFY(db.image(uuid) && db.image(detail));
        QSqlQuery inOwn(db.handle());
        QVERIFY(inOwn.exec(u"SELECT count(*) FROM main.image"_s) && inOwn.next());
        QCOMPARE(inOwn.value(0).toInt(), 0);                  // the pictures are in the original database only
        QVERIFY(db.insert(csr::Table::Propellant, *record));  // a copy of the powder as an own record
        QVERIFY(inOwn.exec(u"SELECT count(*) FROM main.image"_s) && inOwn.next());
        QCOMPARE(inOwn.value(0).toInt(), 2);  // ... now copied
        QVERIFY(db.insert(csr::Table::Propellant, *record));
        QVERIFY(inOwn.exec(u"SELECT count(*) FROM main.image"_s) && inOwn.next());
        QCOMPARE(inOwn.value(0).toInt(), 2);  // not twice
    }
    csr::Database alone;  // without the original database
    QVERIFY(alone.open({}, own));
    const auto img = alone.image(uuid);
    QVERIFY(img);
    QVERIFY(img->data.size() > 1000);
    QVERIFY(alone.image(detail));
    QCOMPARE(img->uuid, uuid);
    QCOMPARE(img->type, u"jpg"_s);

    // a new picture: stored with a generated uuid, once
    csr::Database::Image fresh{.name = u"mine.jpg"_s, .scale = 80.0, .scaleUnit = u"px/mm"_s, .data = QByteArray("jpeg bytes")};
    const auto id = alone.addImage(fresh);
    QVERIFY(id && !id->isEmpty());
    fresh.uuid = *id;
    QCOMPARE(alone.addImage(fresh), id);
    QCOMPARE(alone.image(*id)->scale, 80.0);
    QVERIFY(!alone.addImage({}));  // no data
}

// A *.grtload without a <caliberfile> block (from another tool): the caliber record is looked up by its name (the case is drawn, the
// primer is the caliber's, the pistol calibration applies), and with the project powder's values the Physical Model gives the load's
// pressure (GitHub issue 6: a proven .357 SIG load with N340, about 2800 bar).
void CoreTest::loadWithoutCaliberRecord()
{
    QTemporaryDir dir;
    csr::Database::setProjectDataLocation(QStringLiteral(CSR_SOURCE_DIR "/data"));
    csr::setPhysicalBurnFile(QStringLiteral(CSR_SOURCE_DIR "/data/physical/propellants.json"));
    csr::setPrimerFile(QStringLiteral(CSR_SOURCE_DIR "/data/physical/primers.json"));
    const auto restore = qScopeGuard(
        []
        {
            csr::Database::setProjectDataLocation(u":/data"_s);
            csr::setPrimerFile(QStringLiteral(":/data/physical/primers.json"));
            csr::setPhysicalBurnFile(QStringLiteral(":/data/physical/propellants.json"));
        });
    csr::Database db;
    QVERIFY(db.open({}, dir.filePath(u"own.db"_s)));
    auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/357sig_no_caliberfile.grtload"));
    QVERIFY(lf);
    QVERIFY(lf->caliberFile.entries().empty());
    const auto caliber = db.caliberByName(lf->caliber.text(u"CaliberName"));  // ".357 SIG": the leading dot does not matter
    QVERIFY(caliber);
    QVERIFY(csr::attachCaliberRecord(*lf, *caliber));
    QVERIFY(!csr::attachCaliberRecord(*lf, *caliber));  // only once
    QCOMPARE(lf->caliberFile.text(u"cipname"), u"357 SIG"_s);
    QVERIFY(lf->caliberFile.number(u"P1") > 0.0);
    QVERIFY(csr::ensurePrimer(*lf));
    lf->caliber.set(u"primer", *db.caliberPrimer(lf->caliberFile.text(u"cipname")));
    QCOMPARE(lf->caliber.text(u"primer"), u"SP"_s);

    // the powder of the project: "use the database values" and "use the physical values"
    QSqlQuery q(db.handle());
    QVERIFY(q.exec(u"SELECT id FROM propellant WHERE mname = 'Vihtavuori' AND pname = 'N340' AND source = '%1' LIMIT 1"_s.arg(
                QLatin1String(csr::Database::kSourceProject))) &&
            q.next());
    const auto powder = db.record(csr::Table::Propellant, q.value(0).toInt());
    QVERIFY(powder);
    csr::applyPropellant(*lf, *powder);
    const auto burn = csr::findPhysicalBurn(lf->propellant.text(u"mname"), lf->propellant.text(u"pname"));
    QVERIFY(burn);
    csr::writePhysicalBurn(lf->propellant, burn);
    const csr::SimResult r = csr::simulate(csr::SimInput::fromLoad(*lf), csr::calibrationFor(csr::CalibrationProfile::Physical));
    QVERIFY(r.ok());
    QVERIFY2(r.maxPressure_bar > 2400.0 && r.maxPressure_bar < 3100.0, qPrintable(QString::number(r.maxPressure_bar)));
}

// Br, Bp, Brp of the original's N150 record (Br and Brp follow from the documented formulas, Bp uses an approximated phi(z1)).
void CoreTest::burnFactorsFollowTheModel()
{
    const csr::BurnFactors n150 = csr::burnFactors(0.5814, 3790.0, 1.2184, 1.1286, 0.4597, 0.8169);
    QVERIFY(qAbs(n150.Br - 0.1456) < 2e-4);
    QVERIFY(qAbs(n150.Bp / 0.1691 - 1.0) < 0.04);
    QVERIFY(qAbs(n150.Brp / 0.1578 - 1.0) < 0.03);
    QCOMPARE(csr::burnFactors(0.0, 3790.0, 1.22, 1.0, 0.4, 0.8).Br, 0.0);  // no burn rate: nothing to derive

    // the project's records get them when they are loaded; an edited own record gets new ones
    QTemporaryDir dir;
    csr::Database::setProjectDataLocation(QStringLiteral(CSR_SOURCE_DIR "/data"));
    csr::Database db;
    QVERIFY(db.open({}, dir.filePath(u"own.db"_s)));
    QSqlQuery q(db.handle());
    QVERIFY(q.exec(u"SELECT count(*), sum(Br > 0 AND Bp > 0 AND Brp > 0) FROM propellant"_s) && q.next());
    QVERIFY(q.value(0).toInt() > 0);
    QCOMPARE(q.value(1).toInt(), q.value(0).toInt());

    QVariantMap own{{u"mname"_s, u"Test"_s}, {u"pname"_s, u"X"_s}, {u"Ba"_s, 0.6}, {u"Qex"_s, 3800.0},
                    {u"k"_s, 1.23},          {u"a0"_s, 1.0},       {u"z1"_s, 0.4}, {u"z2"_s, 0.8}};
    const auto id = db.insert(csr::Table::Propellant, own);
    QVERIFY(id);
    const double br = db.record(csr::Table::Propellant, *id)->value(u"Br"_s).toDouble();
    QVERIFY(br > 0.0);
    QVERIFY(db.update(csr::Table::Propellant, *id, {{u"Ba"_s, 1.2}}));
    QVERIFY(qAbs(db.record(csr::Table::Propellant, *id)->value(u"Br"_s).toDouble() / br - 2.0) < 1e-9);
    csr::Database::setProjectDataLocation(u":/data"_s);
}

// The solver's default calibration is the original's; the published-data profile changes the results (and only when it is selected),
// shotshells keep the original's constants.
void CoreTest::calibrationProfiles()
{
    QCOMPARE(csr::calibrationProfile(), csr::CalibrationProfile::Original);
    const auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(lf);
    const csr::SimInput in = csr::SimInput::fromLoad(*lf);
    const csr::SimResult original = csr::simulate(in);
    QVERIFY(original.ok());
    QCOMPARE(csr::simulate(in, csr::calibrationFor(csr::CalibrationProfile::Original)).maxPressure_bar, original.maxPressure_bar);

    const csr::SimResult published = csr::simulate(in, csr::calibrationFor(csr::CalibrationProfile::Published));
    QVERIFY(published.ok());
    QVERIFY(qAbs(published.maxPressure_bar / original.maxPressure_bar - 1.0) > 0.01);  // really another calibration

    csr::setCalibrationProfile(csr::CalibrationProfile::Published);  // the default of simulate() follows the selection
    QCOMPARE(csr::calibrationProfile(), csr::CalibrationProfile::Published);
    QCOMPARE(csr::simulate(in).maxPressure_bar, published.maxPressure_bar);
    csr::SimInput shot = in;  // a shotshell keeps the original's constants
    shot.shotshell = true;
    csr::setCalibrationProfile(csr::CalibrationProfile::Original);
    const double shotOriginal = csr::simulate(shot).maxPressure_bar;
    csr::setCalibrationProfile(csr::CalibrationProfile::Published);
    QCOMPARE(csr::simulate(shot).maxPressure_bar, shotOriginal);
    QCOMPARE(csr::simulateLadder(in).front().result.maxPressure_bar, published.maxPressure_bar);  // the ladder follows it too
    csr::setCalibrationProfile(csr::CalibrationProfile::Original);
    QCOMPARE(csr::simulate(in).maxPressure_bar, original.maxPressure_bar);
    QCOMPARE(csr::simulateLadder(in).front().result.maxPressure_bar, original.maxPressure_bar);
}

// The project's own model (physical profile): converged (the output grid and the tolerance do not change the result), causal (the
// peak pressure does not depend on the barrel length), losses in the energy balance, and the inputs the original ignores act on it.
void CoreTest::physicalModel()
{
    const auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(lf);
    const csr::SimInput in = csr::SimInput::fromLoad(*lf);
    QCOMPARE(csr::calibrationFor(csr::CalibrationProfile::Published).model, csr::SolverModel::Original);  // the empirical constants
    const csr::Calibration cal = csr::calibrationFor(csr::CalibrationProfile::Physical);
    QCOMPARE(cal.model, csr::SolverModel::Physical);
    QVERIFY(cal.gasMassShare > 0.2 && cal.gasMassShare < 1.0 / 3.0);  // fitted, with burning at the breech pressure (Lagrange: 1/3)
    QVERIFY(cal.primerTime_ms > 0.0);
    const csr::SimResult r = csr::simulate(in, cal);
    QVERIFY(r.ok());
    QCOMPARE(r.points.size(), std::size_t{2000});
    QVERIFY(qAbs(r.points.back().x_mm - in.barrelLength_mm) < 1e-6);  // the last point is the muzzle
    QVERIFY(r.heatLoss_J > 0.0 && r.muzzleFrictionEnergy_J > 0.0);
    QVERIFY(r.muzzleEnergy_J + r.heatLoss_J + r.muzzleFrictionEnergy_J < r.propellantEnergy_J);
    // the pressure rise before the bullet moves is sampled at negative times, in time order
    QVERIFY(r.restPhase.size() > 1);
    QVERIFY(r.restPhase.front().t_ms < 0.0 && r.restPhase.back().t_ms <= 0.0);
    QVERIFY(std::ranges::is_sorted(r.restPhase, {}, &csr::RestPoint::t_ms));
    QVERIFY(r.indexPmax < r.points.size() && r.maxPressure_bar >= std::ranges::max_element(r.points, {}, &csr::SimPoint::p_bar)->p_bar);
    QVERIFY(r.indexEnergy95 < r.points.size() && r.indexEnergy95 > r.indexPmax);
    // the summary markers distinguish "met at the first point" (0) from "never" (points.size())
    csr::SimInput never = in;
    never.z1 = 2.0;
    never.z2 = 3.0;
    const csr::SimResult noMarker = csr::simulate(never, cal);
    QVERIFY(noMarker.ok());
    QCOMPARE(noMarker.indexZ1, noMarker.points.size());
    QCOMPARE(noMarker.indexZ2, noMarker.points.size());
    never.z1 = 0.0;
    never.z2 = 0.8;
    const csr::SimResult firstPoint = csr::simulate(never, cal);
    QVERIFY(firstPoint.ok());
    QCOMPARE(firstPoint.indexZ1, std::size_t{0});

    const auto rel = [](double a, double b) { return qAbs(a / b - 1.0); };
    // the friction energy is the work of the reported friction force over the bore, without the engraving and the air work
    QVERIFY(rel(r.muzzleFrictionEnergy_J, r.frictionForce_N * (r.points.back().x_mm - r.points.front().x_mm - in.bulletJump_mm) * 1e-3) <
            1e-9);
    const csr::SimResult coarse = csr::simulate(in, cal, 200);
    // 1e-5: the case-neck friction ends with a kink where the bullet leaves the neck, which the adaptive steps meet slightly differently
    QVERIFY(rel(coarse.muzzleVelocity_ms, r.muzzleVelocity_ms) < 1e-5);
    QVERIFY(rel(coarse.maxPressure_bar, r.maxPressure_bar) < 5e-4);  // the peak is the integration's own, not the grid's (neck kink: 2e-4)
    csr::Calibration fine = cal;
    fine.integrationTolerance = 1e-9;
    QVERIFY(rel(csr::simulate(in, fine).muzzleVelocity_ms, r.muzzleVelocity_ms) < 1e-4);
    for (const double xe : {300.0, 1200.0})
    {
        csr::SimInput other = in;
        other.barrelLength_mm = xe;
        QVERIFY(rel(csr::simulate(other, cal).maxPressure_bar, r.maxPressure_bar) < 1e-3);
    }
    const auto velocity = [&](auto change)
    {
        csr::SimInput other = in;
        change(other);
        return csr::simulate(other, cal).muzzleVelocity_ms;
    };
    QVERIFY(velocity([](csr::SimInput &i) { i.twistLength_mm = 0.0; }) > r.muzzleVelocity_ms);    // spin takes energy
    QVERIFY(velocity([](csr::SimInput &i) { i.bulletLength_mm *= 1.3; }) < r.muzzleVelocity_ms);  // longer bearing surface
    QVERIFY(velocity([](csr::SimInput &i) { i.covolumeEta = 1.1; }) != r.muzzleVelocity_ms);      // the covolume of the record
    QVERIFY(velocity([](csr::SimInput &i) { i.temperature_C = -10.0; }) < r.muzzleVelocity_ms);

    QCOMPARE(r.points.front().v_ms, 0.0);  // the curves begin when the bullet moves: at rest only the first point
    QCOMPARE(r.points.front().t_ms, 0.0);
    QVERIFY(r.points[1].v_ms > 0.0);
    QVERIFY(r.points.front().p_bar >= in.startPressure_bar);

    csr::SimInput shot = in;  // a shotshell keeps the original's constants also with the physical ones given explicitly
    shot.shotshell = true;
    QCOMPARE(csr::simulate(shot, cal).maxPressure_bar, csr::simulate(shot, csr::Calibration{}).maxPressure_bar);

    csr::SimInput slick = in;  // a negative extra friction adds force in the original's model, but only up to half the pressure force
    slick.extraFriction_bar = -5000.0;
    const double limited = csr::simulate(slick, csr::Calibration{}).maxPressure_bar;
    slick.extraFriction_bar = -50000.0;
    QCOMPARE(csr::simulate(slick, csr::Calibration{}).maxPressure_bar, limited);
    slick.extraFriction_bar = -100.0;
    QVERIFY(csr::simulate(slick, csr::Calibration{}).maxPressure_bar != limited);

    csr::SimInput deep = in;  // a deeply seated round nose: the ogive frees powder space that the full cylinder took
    deep.seatingDepth_mm = 0.95 * deep.bulletLength_mm;
    QVERIFY(csr::bulletIntrusionPhysical_m3(deep) < csr::bulletIntrusion_m3(deep));
    csr::SimInput shallow = in;  // the nose is not inside the case: both volumes are equal
    shallow.seatingDepth_mm = 0.25 * shallow.bulletLength_mm;
    QCOMPARE(csr::bulletIntrusionPhysical_m3(shallow), csr::bulletIntrusion_m3(shallow));

    csr::SimInput ball = in;  // a geometric ball surface: phi(0) = amplitude, phi(0.5) = amplitude * 0.5^(2/3)
    ball.physicalBurn =
        csr::PhysicalBurn{.Ba = 1.0, .a0 = 0.0, .z1 = 0.3, .z2 = 0.6, .grain = csr::GrainShape::Ball, .grainAmplitude = 1.2};
    const auto ballCurve = csr::vivacityCurve(ball, cal, 3);
    QVERIFY(qAbs(ballCurve.front() - 1.2) < 1e-12);
    QVERIFY(qAbs(ballCurve[1] - 1.2 * std::pow(0.5, 2.0 / 3.0)) < 1e-9);
    QVERIFY(csr::simulate(ball, cal).ok());

    ball.physicalBurn->grain = csr::GrainShape::Cylinder;  // a single-perforated cylinder changes the surface curve
    ball.physicalBurn->grainLd = 1.2;
    ball.physicalBurn->grainHole = 0.3;
    const auto cylinderCurve = csr::vivacityCurve(ball, cal, 101);
    QVERIFY(qAbs(cylinderCurve.front() - 1.2) < 1e-9);
    QVERIFY(qAbs(cylinderCurve[50] - ballCurve[1]) > 1e-3);
    QVERIFY(csr::simulate(ball, cal).ok());

    csr::Calibration otherShare = cal;  // the Lagrange share is used by the model, not the load's Sebert factor
    otherShare.gasMassShare = 0.10;
    QVERIFY(csr::simulate(in, otherShare).maxPressure_bar != r.maxPressure_bar);
    // the switches of the gas-column model work and keep the energy balance; the shipped constants take a fraction of the chambrage
    // (fitted 2026-11-18), burn at the breech pressure and take the nose length from the mass
    QVERIFY(cal.chambrage > 0.0 && cal.chambrage < 1.0 && cal.burnAtBreech == 1.0 && cal.noseFromMass == 1.0);
    csr::Calibration lagrange = cal;
    lagrange.gasMassShare = 1.0 / 3.0;
    lagrange.burnAtBreech = 0.0;  // the mean pressure is below the breech pressure: slower burning
    QVERIFY(csr::simulate(in, lagrange).maxPressure_bar < r.maxPressure_bar);
    csr::Calibration chambrage = lagrange;
    chambrage.chambrage = 1.0;  // a bottleneck case: less of the charge moves at the start
    const csr::SimResult wide = csr::simulate(in, chambrage);
    QVERIFY(wide.ok() && wide.maxPressure_bar != csr::simulate(in, lagrange).maxPressure_bar);
    QVERIFY(wide.muzzleEnergy_J + wide.heatLoss_J + wide.muzzleFrictionEnergy_J < wide.propellantEnergy_J);
    csr::SimInput straight = in;  // a case no wider than the bore: no chambrage
    straight.caseVolume_cm3 = 0.5 * in.boreArea_mm2 * in.startPosition_mm() * 1e-3;
    straight.charge_g = 0.3 * in.charge_g;
    straight.seatingDepth_mm = 0.0;
    QVERIFY(csr::simulate(straight, lagrange).ok());
    QCOMPARE(csr::simulate(straight, chambrage).maxPressure_bar, csr::simulate(straight, lagrange).maxPressure_bar);
    csr::Calibration oneCalibre = cal;  // the nose of a spitzer is longer than one calibre: shorter bearing surface
    oneCalibre.noseFromMass = 0.0;
    QVERIFY(csr::bearingLength_m(in, cal) < csr::bearingLength_m(in, oneCalibre));
    QVERIFY(csr::bearingLength_m(in, cal) >= 0.3 * in.bulletDiameter_mm * 1e-3);
    QVERIFY(rel(csr::bearingLength_m(in, oneCalibre),
                (in.bulletLength_mm - in.bulletDiameter_mm - (in.tailType == 2 ? in.tailLength_mm : 0.0)) * 1e-3) < 1e-12);
    csr::SimInput handgunIn = in;  // pistol and revolver cartridges have their own sliding stress
    handgunIn.handgun = true;
    // a handgun's start pressure (0.3 x pMax) is above 10 % of the peak: that crossing is in the rest phase (negative time)
    const csr::SimResult handgun = csr::simulate(handgunIn, cal);
    QVERIFY(handgun.ok());
    QVERIFY(handgun.restPhase.size() > 1 && handgun.restPhase.front().t_ms < 0.0);
    QVERIFY(handgun.points.front().p_bar >= 0.1 * handgun.maxPressure_bar);
    QVERIFY(handgun.pmax10Time_ms < 0.0);
    csr::Calibration slide = cal;
    slide.slideStressHandgun_MPa = 2.0 * cal.slideStressHandgun_MPa;
    QVERIFY(csr::simulate(handgunIn, slide).muzzleVelocity_ms < csr::simulate(handgunIn, cal).muzzleVelocity_ms);
    QCOMPARE(csr::simulate(in, slide).muzzleVelocity_ms, r.muzzleVelocity_ms);
    // the classes' own constants: a handgun value acts on pistol and revolver cartridges only, NaN takes the rifle value
    csr::Calibration impetus = cal;
    impetus.impetusFactorHandgun = 1.1 * cal.impetusFactor;
    QVERIFY(csr::simulate(handgunIn, impetus).muzzleVelocity_ms > csr::simulate(handgunIn, csr::handgunCalibration(cal)).muzzleVelocity_ms);
    QCOMPARE(csr::simulate(in, impetus).muzzleVelocity_ms, r.muzzleVelocity_ms);
    QCOMPARE(csr::handgunCalibration(impetus).impetusFactor, 1.1 * cal.impetusFactor);
    csr::Calibration unset = cal;
    unset.burnExponentHandgun = csr::kSameAsRifle;
    QCOMPARE(csr::handgunCalibration(unset).burnExponent, cal.burnExponent);
    // rifle burn exponent -0.10 (2026-12-15, was -0.155): the pressure rises more from a start load (-13 % charge) to the maximum load;
    // the handgun set keeps its own exponent
    QVERIFY(cal.burnExponent > -0.12 && cal.burnExponent < -0.08);
    QVERIFY(csr::handgunCalibration(cal).burnExponent > -0.05);
    csr::Calibration flatter = cal;
    flatter.burnExponent = -0.155;
    csr::SimInput startLoad = in;
    startLoad.charge_g = 0.87 * in.charge_g;
    const auto pressureRise = [&](const csr::Calibration &c)
    { return csr::simulate(in, c).maxPressure_bar / csr::simulate(startLoad, c).maxPressure_bar; };
    QVERIFY(pressureRise(cal) > pressureRise(flatter));
    // the low-pressure burn law: off by default; switched on, the powder burns relatively slower at low pressure, so the start load
    // loses more pressure than the maximum load (a steeper rise); the handgun value acts on pistol and revolver cartridges only
    QCOMPARE(cal.burnLowExponent, 0.0);
    csr::Calibration lowBurn = cal;
    lowBurn.burnLowExponent = 0.3;
    lowBurn.burnLowPressure_bar = 1500.0;
    QVERIFY(csr::simulate(in, lowBurn).ok());
    QVERIFY(csr::simulate(in, lowBurn).maxPressure_bar < r.maxPressure_bar);
    QVERIFY(pressureRise(lowBurn) > pressureRise(cal));
    csr::Calibration lowBurnHandgun = cal;
    lowBurnHandgun.burnLowExponentHandgun = 0.3;
    QCOMPARE(csr::simulate(in, lowBurnHandgun).maxPressure_bar, r.maxPressure_bar);
    QVERIFY(csr::simulate(handgunIn, lowBurnHandgun).maxPressure_bar < csr::simulate(handgunIn, cal).maxPressure_bar);
    bool listed = false;  // the handgun values can be set by name like every constant (csr_eval --set, the fits)
    for (const auto &p : csr::parameters(impetus)) listed = listed || std::string_view(p.name) == "impetusFactorHandgun";
    QVERIFY(listed);

    csr::Calibration instantPrimer = cal;  // a finite primer release changes the start
    instantPrimer.primerTime_ms = 0.0;
    QVERIFY(csr::simulate(in, instantPrimer).maxPressure_bar != r.maxPressure_bar);
    QCOMPARE(cal.ignitionFillExponent, 0.0);  // the flame spread does not depend on the fill in the shipped set
    csr::Calibration fillSpread = cal;
    fillSpread.ignitionFillExponent = 2.0;
    QVERIFY(csr::simulate(in, fillSpread).ok() && csr::simulate(in, fillSpread).maxPressure_bar != r.maxPressure_bar);
    QCOMPARE(cal.heatFillExponent, 0.0);  // neither do the losses
    QCOMPARE(cal.slideFillExponent, 0.0);
    // the moving gas share falls with charge / bullet for rifles only (2026-11-18)
    QVERIFY(cal.gasShareRatioExponent > 0.0);
    QCOMPARE(csr::handgunCalibration(cal).gasShareRatioExponent, 0.0);
    for (double csr::Calibration::*k :
         {&csr::Calibration::heatFillExponent, &csr::Calibration::slideFillExponent, &csr::Calibration::gasShareRatioExponent})
    {
        csr::Calibration fillLoss = cal;
        fillLoss.*k = 1.0;
        QVERIFY(csr::simulate(in, fillLoss).ok() && csr::simulate(in, fillLoss).muzzleVelocity_ms != r.muzzleVelocity_ms);
    }
    csr::Calibration noPrimer = cal;  // no primer energy: the powder never reaches the start pressure, reported cleanly
    noPrimer.primerEnergy_J = 0.0;
    QCOMPARE(csr::simulate(in, noPrimer).status, csr::SimStatus::BulletStuck);

    // the start resistance is fitted (share x start pressure, decaying over the bearing length) but every part is a working knob
    csr::Calibration shortEngraving = cal;
    shortEngraving.engravingLength_mm = 5.0;
    QVERIFY(csr::simulate(in, shortEngraving).maxPressure_bar != r.maxPressure_bar);
    csr::Calibration absoluteEngraving = cal;  // independent of the start pressure
    absoluteEngraving.engravingPressure_bar = 150.0;
    QVERIFY(csr::simulate(in, absoluteEngraving).maxPressure_bar != r.maxPressure_bar);
    csr::Calibration neck = cal;  // case-neck friction instead of the constant free-run release force
    neck.neckStress_MPa = 2.0;
    QVERIFY(csr::simulate(in, neck).maxPressure_bar != r.maxPressure_bar);
    QVERIFY(csr::simulate(in, neck).ok());
    csr::SimInput pistol = in;  // handguns have their own start resistance (fitted share x start pressure) and rifles an absolute one
    pistol.handgun = true;
    csr::Calibration sameForBoth = cal;
    sameForBoth.engravingShareHandgun = csr::kSameAsRifle;
    sameForBoth.engravingLengthHandgun_mm = csr::kSameAsRifle;
    QVERIFY(csr::simulate(pistol, cal).maxPressure_bar != csr::simulate(pistol, sameForBoth).maxPressure_bar);
    QCOMPARE(csr::simulate(in, cal).maxPressure_bar, csr::simulate(in, sameForBoth).maxPressure_bar);  // rifles are not affected
    // the handgun start pressure holds in every barrel: the peak pressure must not jump with the barrel length (issue #11, 15" -> 16")
    for (const auto [shorter, longer] : {std::pair{381.0, 406.4}, std::pair{254.0, 610.0}})
    {
        csr::SimInput a = pistol, b = pistol;
        a.barrelLength_mm = shorter;
        b.barrelLength_mm = longer;
        const csr::SimResult ra = csr::simulate(a, cal), rb = csr::simulate(b, cal);
        QVERIFY(ra.ok() && rb.ok());
        QVERIFY2(qAbs(rb.maxPressure_bar / ra.maxPressure_bar - 1.0) < 0.01,
                 qPrintable(u"%1 / %2 bar"_s.arg(ra.maxPressure_bar).arg(rb.maxPressure_bar)));
        QVERIFY(rb.muzzleVelocity_ms > ra.muzzleVelocity_ms);
    }
    csr::SimInput jump = in;
    jump.bulletJump_mm = 1.0;
    QVERIFY(csr::simulate(jump, cal).ok());
    QVERIFY(csr::simulate(jump, cal).maxPressure_bar < r.maxPressure_bar);

    csr::SimInput weak = in;  // far too little powder for a long, heavy bullet in a long barrel
    weak.charge_g = 0.05;
    weak.bulletMass_g = 40.0;
    weak.barrelLength_mm = 3000.0;
    weak.extraFriction_bar = 300.0;
    QCOMPARE(csr::simulate(weak, cal).status, csr::SimStatus::BulletStuck);
}

// The physical burn values travel in the load file (physBa ... physRef): written when a project powder with such values is chosen,
// used by the physical model only while Ba, a0, z1, z2 are unchanged, removed for a powder without values.
void CoreTest::physicalBurnInLoad()
{
    QTemporaryDir dir;
    const QString file = dir.filePath(u"physical.json"_s);
    {
        QFile f(file);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(R"({"propellants": [{"mname": "Test", "pname": "P1", "record": {"Ba": 0.6, "a0": 0, "z1": 0.3, "z2": 0.6},
                    "Ba": 0.9, "a0": 1.5, "z1": 0.4, "z2": 0.75,
                    "grain": {"shape": "cylinder", "ld": 1.2, "hole": 0.3, "amplitude": 1.1}}]})");
    }
    csr::setPhysicalBurnFile(file);
    const QVariantMap powder{{u"mname"_s, u"Test"_s}, {u"pname"_s, u"P1"_s}, {u"Ba"_s, 0.6}, {u"a0"_s, 0.0},    {u"z1"_s, 0.3},
                             {u"z2"_s, 0.6},          {u"Qex"_s, 3800.0},    {u"k"_s, 1.22}, {u"pc"_s, 1600.0}, {u"pcd"_s, 900.0}};
    QVERIFY(csr::physicalBurnOf(powder));
    QVariantMap other = powder;
    other.insert(u"Ba"_s, 0.61);  // another lot of the same powder
    QVERIFY(!csr::physicalBurnOf(other));

    auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(lf);
    csr::applyPropellant(*lf, powder);
    const auto again = csr::LoadFile::parse(lf->toXml());  // through the file format
    QVERIFY(again);
    csr::SimInput in = csr::SimInput::fromLoad(*again);
    QVERIFY(in.physicalBurn);
    QCOMPARE(in.physicalBurn->Ba, 0.9);
    QCOMPARE(in.physicalBurn->z2, 0.75);
    QVERIFY(in.physicalBurn->grain == csr::GrainShape::Cylinder);  // the geometric surface travels with the load
    QCOMPARE(in.physicalBurn->grainLd, 1.2);
    QCOMPARE(in.physicalBurn->grainHole, 0.3);
    QCOMPARE(in.physicalBurn->grainAmplitude, 1.1);
    const csr::Calibration cal = csr::calibrationFor(csr::CalibrationProfile::Physical);
    const double withValues = csr::simulate(in, cal).muzzleVelocity_ms;
    QVERIFY(withValues > 0.0);
    in.physicalBurn.reset();
    QVERIFY(csr::simulate(in, cal).muzzleVelocity_ms != withValues);  // the model really uses them

    csr::LoadFile edited = *again;
    edited.propellant.set(u"Ba", 0.65);  // the user changes the burn rate: the physical values no longer apply
    QVERIFY(!csr::SimInput::fromLoad(edited).physicalBurn);
    csr::applyPropellant(edited, other);  // a powder without values removes them
    QVERIFY(!edited.propellant.find(u"physBa"));

    csr::LoadFile older = *again;  // saved before the physical values existed: they are added when it is opened
    csr::writePhysicalBurn(older.propellant, std::nullopt);
    csr::applyPropellant(older, powder);
    csr::writePhysicalBurn(older.propellant, std::nullopt);
    QVERIFY(!csr::SimInput::fromLoad(older).physicalBurn);
    QVERIFY(csr::attachPhysicalBurn(older.propellant));
    QVERIFY(csr::SimInput::fromLoad(older).physicalBurn);
    QVERIFY(!csr::attachPhysicalBurn(older.propellant));  // already there
    csr::setPhysicalBurnFile(QStringLiteral(CSR_SOURCE_DIR "/data/physical/propellants.json"));
}

// The factor on the physical burn rates of pistol and revolver cartridges comes from calibers.json next to the powder file: an entry of the
// caliber, else the class of its rim (1 in the shipped file), 1 without the file; the load's SimInput carries it for handgun cartridges only.
void CoreTest::physicalCaliberScale()
{
    QTemporaryDir dir;
    {
        QFile f(dir.filePath(u"calibers.json"_s));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(
            R"({"autoScale": 1.2, "rimmedScale": 0.9, "rimmedFrom": 1.045, "calibers": [{"cipname": "9 mm Luger", "burnScale": 1.16}]})");
    }
    csr::setPhysicalBurnFile(dir.filePath(u"propellants.json"_s));
    QCOMPARE(csr::physicalCaliberScale(u"9 MM Luger"_s, 1.0), 1.16);  // own entry, any case
    QCOMPARE(csr::physicalCaliberScale(u"380 Auto"_s, 1.0), 1.2);     // class of a small rim
    QCOMPARE(csr::physicalCaliberScale(u"38 Special"_s, 1.16), 0.9);  // rimmed
    QCOMPARE(csr::physicalCaliberScale(u"Unknown"_s, 0.0), 1.0);      // no geometry, no entry
    csr::setPhysicalBurnFile(dir.filePath(u"none/propellants.json"_s));
    QCOMPARE(csr::physicalCaliberScale(u"9 mm Luger"_s, 1.0), 1.0);  // no file
    csr::setPhysicalBurnFile(QStringLiteral(CSR_SOURCE_DIR "/data/physical/propellants.json"));
    QVERIFY(csr::physicalCaliberScale(u"9 mm Luger"_s, 1.0) > 1.05);     // the shipped factors
    QVERIFY(csr::physicalCaliberScale(u"40 S.& W."_s, 1.0) > 1.01);      // the auto-loading cartridges run slow without their factor
    QVERIFY(csr::physicalCaliberScale(u"300 Norma Mag"_s, 0.0) > 1.05);  // rifle calibers have factors too (2026-10-19)
    QVERIFY(csr::physicalCaliberScale(u"45-70 Govt."_s, 0.0) < 0.96);
    QCOMPARE(csr::physicalCaliberScale(u"7 x 57"_s, 0.0), 1.0);  // a factor within 1 % of 1 is not stored

    // a rifle load carries the factor of its caliber (the 8 x 57 IS has 0.98, a pistol load keeps the class rule)
    auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(lf);
    const double rifleScale = csr::SimInput::fromLoad(*lf).caliberBurnScale;
    QCOMPARE(rifleScale, csr::physicalCaliberScale(lf->caliberFile.text(u"cipname"), 0.0));
    QVERIFY(rifleScale < 1.0);
}

// A boat-tail or hollow-base bullet without tail dimensions gets typical ones, so the base type changes the result; given dimensions stay.
void CoreTest::tailEstimates()
{
    auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(lf);
    csr::EntryList &prj = lf->projectile;
    QVERIFY(!csr::completeTail(prj));  // boat tail with all dimensions: unchanged
    QCOMPARE(prj.number(u"gtailh"), 5.1);

    for (const QStringView key : {u"gtailh", u"gTailDiaA", u"gTailDiaB"}) prj.set(key, 0.0);
    prj.set(u"gTailType", 0.0);
    QVERIFY(!csr::completeTail(prj));  // flat base: nothing to fill
    const double flat = csr::simulate(csr::SimInput::fromLoad(*lf)).maxPressure_bar;

    prj.set(u"gTailType", 2.0);
    QVERIFY(csr::completeTail(prj));
    const double D = prj.number(u"Dbul");
    QVERIFY(qAbs(prj.number(u"gtailh") - 0.53 * D) < 0.01);
    QVERIFY(qAbs(prj.number(u"gTailDiaB") - 0.835 * D) < 0.01);
    QVERIFY(csr::simulate(csr::SimInput::fromLoad(*lf)).maxPressure_bar < flat);  // more powder space

    prj.set(u"Dbul", 2.0 * D);  // a new diameter: the estimates follow it, entered values would stay
    QVERIFY(csr::completeTail(prj, D));
    QVERIFY(qAbs(prj.number(u"gtailh") - 0.53 * 2.0 * D) < 0.01);
    prj.set(u"gtailh", 7.0);
    QVERIFY(!csr::completeTail(prj, 2.0 * D));
    prj.set(u"Dbul", D);
    QVERIFY(!csr::completeTail(prj, 2.0 * D));  // the length was entered: nothing is replaced
    QCOMPARE(prj.number(u"gtailh"), 7.0);

    prj.set(u"gTailDiaB", 0.0);  // a boat tail ending in a point is a missing value
    QVERIFY(csr::completeTail(prj));
    QVERIFY(prj.number(u"gTailDiaB") > 0.0);

    for (const QStringView key : {u"gtailh", u"gTailDiaA", u"gTailDiaB"}) prj.set(key, 0.0);
    prj.set(u"gTailType", 1.0);
    QVERIFY(csr::completeTail(prj));
    QVERIFY(qAbs(prj.number(u"gtailh") - 0.055 * D) < 0.01);
    QVERIFY(csr::simulate(csr::SimInput::fromLoad(*lf)).maxPressure_bar < flat);  // the cavity adds volume
}

// Trimming the case: the bullet stays where it is (overall length kept), the seating depth and the case volume (neck inside) follow;
// the powder space behind the bullet stays, so the result hardly changes.
void CoreTest::caseLengthChange()
{
    auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(lf);
    const csr::SimInput before = csr::SimInput::fromLoad(*lf);
    const double oal = lf->caliber.number(u"oal"), depth = lf->projectile.number(u"gdepth"), volume = lf->caliber.number(u"casevol");
    lf->caliber.set(u"caselen", before.caseLength_mm - 1.0);
    QVERIFY(csr::followCaseLength(lf->caliber, lf->projectile, before.caseLength_mm));
    const csr::SimInput after = csr::SimInput::fromLoad(*lf);
    QCOMPARE(lf->caliber.number(u"oal"), oal);
    QVERIFY(qAbs(lf->projectile.number(u"gdepth") - (depth - 1.0)) < 1e-9);
    const double area = std::numbers::pi / 4.0 * before.bulletDiameter_mm * before.bulletDiameter_mm;
    QVERIFY(qAbs(lf->caliber.number(u"casevol") - (volume - area * 1e-3)) < 1e-9);
    QVERIFY(qAbs(after.startPosition_mm() - before.startPosition_mm()) < 1e-9);  // the bullet base did not move
    for (const auto profile : {csr::CalibrationProfile::Original, csr::CalibrationProfile::Physical})
    {
        const csr::Calibration cal = csr::calibrationFor(profile);
        QVERIFY(qAbs(csr::simulate(after, cal).maxPressure_bar / csr::simulate(before, cal).maxPressure_bar - 1.0) < 0.01);
    }
    QVERIFY(!csr::followCaseLength(lf->caliber, lf->projectile, after.caseLength_mm));  // no change, nothing to do
}

// The original's Ba*phi(z) curve has no jumps (documentation, "Form functions"): the three phases join at z1 and z2
// and the curve drops towards z = 1.
void CoreTest::burnRateCurveIsContinuous()
{
    for (const char *file : {"/8x57is.grtload", "/measurements.grtload"})
    {
        const auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR) + QLatin1String(file));
        QVERIFY(lf);
        const csr::SimInput in = csr::SimInput::fromLoad(*lf);
        const std::vector<double> curve = csr::vivacityCurve(in, {}, 2001);
        QCOMPARE(curve.size(), std::size_t{2001});
        const double start = curve.front();
        QVERIFY(start > 0.0);
        double biggestStep = 0.0;
        for (std::size_t i = 1; i < curve.size(); ++i) biggestStep = std::max(biggestStep, std::abs(curve[i] - curve[i - 1]));
        QVERIFY2(biggestStep < 0.01 * start, file);  // a jump of 1 % of the start value within 0.05 % of z
        QVERIFY(curve.back() > 0.0);
        // below the start value; since the refit of 2026-10-27 (burnout batch) not below half of it: the original's rate per bar, measured on
        // the reference runs, does not fall towards z = 1
        QVERIFY(curve.back() < start);
        // the curve peaks within the first phases and then falls (apart from a tiny bend where phase 3 starts)
        const auto peak = std::ranges::max_element(curve);
        for (auto it = peak + 1; it != curve.end(); ++it) QVERIFY2(*it <= *(it - 1) + 0.005 * start, file);
    }
}

// Measured on the original (batch 10): a bullet jump (also with the field locked) lowers pressure and velocity, the 8x57
// base load by 2.5 % / 0.5 % at 1 mm and 9.4 % / 2.1 % at 4 mm.
void CoreTest::bulletJumpLowersThePressure()
{
    const auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(lf);
    csr::SimInput in = csr::SimInput::fromLoad(*lf);
    QCOMPARE(in.bulletJump_mm, 0.0);
    const csr::SimResult base = csr::simulate(in);
    in.bulletJump_mm = 1.0;
    const csr::SimResult j1 = csr::simulate(in);
    in.bulletJump_mm = 4.0;
    const csr::SimResult j4 = csr::simulate(in);
    QVERIFY(base.ok() && j1.ok() && j4.ok());
    const auto rel = [](double a, double b) { return 100.0 * (a / b - 1.0); };
    QCOMPARE_LT(std::abs(rel(j1.maxPressure_bar, base.maxPressure_bar) + 2.5), 1.0);
    QCOMPARE_LT(std::abs(rel(j4.maxPressure_bar, base.maxPressure_bar) + 9.4), 2.0);
    QCOMPARE_LT(std::abs(rel(j4.muzzleVelocity_ms, base.muzzleVelocity_ms) + 2.1), 0.5);
    QCOMPARE(j4.effectiveCaseVolume_cm3, base.effectiveCaseVolume_cm3);  // the case and the charge rule do not change
}

void CoreTest::datesAreStoredAsIso()
{
    QCOMPARE(csr::normalizedDate(u"2021-10-08"_s), u"2021-10-08"_s);
    QCOMPARE(csr::normalizedDate(u"2021-10-08 22:56:13"_s), u"2021-10-08"_s);  // the original's image dates
    QCOMPARE(csr::normalizedDate(u"2021-1-8"_s), u"2021-01-08"_s);
    QCOMPARE(csr::normalizedDate(u"2021/10/08"_s), u"2021-10-08"_s);
    QCOMPARE(csr::normalizedDate(u"8.10.2021"_s), u"2021-10-08"_s);
    QCOMPARE(csr::normalizedDate(QDate(2026, 10, 2)), u"2026-10-02"_s);
    QCOMPARE(csr::normalizedDate(u""_s), QString());
    QCOMPARE(csr::normalizedDate(u"0000-00-00"_s), QString());  // "no date" in the original database
    QVERIFY(!csr::normalizedDate(u"2021-13-01"_s));
    QVERIFY(!csr::normalizedDate(u"31.02.2021"_s));
    QVERIFY(!csr::normalizedDate(u"yesterday"_s));

    QTemporaryDir dir;
    csr::Database db;
    QVERIFY(db.open({}, dir.filePath(u"own.db"_s)));
    QString error;
    const auto id =
        db.insert(csr::Table::Caliber, {{u"cipname"_s, u"Test"_s}, {u"cipdate"_s, u"14.6.1984"_s}, {u"ciprevdate"_s, u""_s}}, &error);
    QVERIFY2(id, qPrintable(error));
    auto rec = db.record(csr::Table::Caliber, *id);
    QCOMPARE(rec->value(u"cipdate"_s).toString(), u"1984-06-14"_s);
    QCOMPARE(rec->value(u"ciprevdate"_s).toString(), QString());
    QCOMPARE(rec->value(u"cdate"_s).toString(), QDate::currentDate().toString(Qt::ISODate));  // not given: today
    QVERIFY(!db.update(csr::Table::Caliber, *id, {{u"cipdate"_s, u"someday"_s}}, &error));
    QVERIFY(error.contains(u"yyyy-MM-dd"_s));
    QVERIFY(!db.insert(csr::Table::Caliber, {{u"cipname"_s, u"Bad"_s}, {u"cdate"_s, u"2021-02-30"_s}}));
    QVERIFY(db.update(csr::Table::Caliber, *id, {{u"ciprevdate"_s, u"2012/9/25"_s}}));
    QCOMPARE(db.record(csr::Table::Caliber, *id)->value(u"ciprevdate"_s).toString(), u"2012-09-25"_s);

    // project files: dates must already be in the form yyyy-MM-dd
    const auto schema = db.schema(csr::Table::Caliber);
    const auto problems = [&](const QString &date)
    { return csr::projectdata::check(csr::Table::Caliber, {{u"cipname"_s, u"X"_s}, {u"cipdate"_s, date}}, schema).join(u'|'); };
    QVERIFY(!problems(u"1984-06-14"_s).contains(u"cipdate"_s));
    QVERIFY(!problems(u""_s).contains(u"cipdate"_s));
    QVERIFY(problems(u"14.06.1984"_s).contains(u"cipdate"_s));
    QVERIFY(problems(u"1984-6-14"_s).contains(u"cipdate"_s));
}

// Shotshells have their own terms (bigger powder space, wad friction, energy); everything else is untouched.
void CoreTest::shotshellModel()
{
    const auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(lf);
    csr::SimInput in = csr::SimInput::fromLoad(*lf);
    QVERIFY(!in.shotshell);
    const csr::SimResult cartridge = csr::simulate(in);
    in.shotshell = true;
    const csr::SimResult shot = csr::simulate(in);
    QVERIFY(cartridge.ok() && shot.ok());
    QCOMPARE_LT(shot.maxPressure_bar, 0.8 * cartridge.maxPressure_bar);  // more powder space: much lower pressure
    QCOMPARE_LT(shot.muzzleVelocity_ms, cartridge.muzzleVelocity_ms);
    csr::Calibration neutral;  // the terms off: identical to a cartridge
    neutral.shotCapacityFactor = 1.0;
    neutral.shotFrictionShare = 0.0;
    neutral.shotEnergyFactor = 1.0;
    QCOMPARE(csr::simulate(in, neutral).maxPressure_bar, cartridge.maxPressure_bar);
}

void CoreTest::measurementStatistics()
{
    const std::array values{844.6, 850.1, 0.0, 848.0, 850.4};  // 0 = not measured
    const csr::ShotStatistics s = csr::statistics(values);
    QCOMPARE(s.count, 4);
    QCOMPARE_LT(std::abs(s.mean - 848.275), 1e-9);
    QCOMPARE_LT(std::abs(s.extremeSpread() - 5.8), 1e-9);
    QCOMPARE_LT(std::abs(s.sd - 2.67255), 1e-4);
    QCOMPARE(csr::statistics(std::array{0.0}).count, 0);
    QCOMPARE(csr::statistics(std::array{900.0}).sd, 0.0);
}

// An ignored shot stays in the series (own format) but not in the statistics; the *.grtload export leaves it out.
// The remark is the shot's name attribute, which the original writes empty.
void CoreTest::measurementIgnoredSeriesAndConditions()
{
    std::vector<csr::Measurement> series(2);
    for (int i = 0; i < 2; ++i)
    {
        series[static_cast<std::size_t>(i)].title = QStringLiteral("S%1").arg(i + 1);
        series[static_cast<std::size_t>(i)].charges = {csr::MeasuredCharge::create(u"A"_s, 2.5)};
        series[static_cast<std::size_t>(i)].charges[0].shots = {{.velocity_ms = 800.0 + 10.0 * i}};
    }
    series[1].ignored = true;
    series[0].temperature_c = 21.5;
    series[0].airPressure_bar = 1.013;
    series[0].humidity_percent = 45.0;
    const QString appendix = csr::writeMeasurements(u"<note index=\"1\" />"_s, series);
    const auto back = csr::readMeasurements(appendix);
    QCOMPARE(back.size(), std::size_t{2});
    QVERIFY(!back[0].ignored);
    QVERIFY(back[1].ignored);
    QCOMPARE(*back[0].temperature_c, 21.5);
    QCOMPARE(*back[0].airPressure_bar, 1.013);
    QCOMPARE(*back[0].humidity_percent, 45.0);
    QVERIFY(!back[1].temperature_c);

    // clearing a value removes the attribute
    auto edited = back;
    edited[0].temperature_c.reset();
    edited[1].ignored = false;
    const auto again = csr::readMeasurements(csr::writeMeasurements(appendix, edited));
    QVERIFY(!again[0].temperature_c);
    QVERIFY(!again[1].ignored);

    // the export for the original leaves the ignored series out
    const auto exported = csr::readMeasurements(csr::withoutIgnoredShots(appendix));
    QCOMPARE(exported.size(), std::size_t{1});
    QCOMPARE(exported[0].title, u"S1"_s);
}

void CoreTest::measurementIgnoredShotsAndRemarks()
{
    csr::Measurement m{.title = u"M"_s, .charges = {csr::MeasuredCharge::create(u"A"_s, 2.5)}, .attributes = {}};
    m.charges[0].shots = {{.name = u"cold bore"_s, .velocity_ms = 800.0},
                          {.name = u"flyer & co"_s, .velocity_ms = 700.0, .pressure_bar = 2000.0, .ignored = true},
                          {.velocity_ms = 810.0, .pressure_bar = 3000.0}};
    const csr::ShotStatistics v = csr::velocityStatistics(m.charges[0]);
    QCOMPARE(v.count, 2);
    QCOMPARE(v.mean, 805.0);
    QCOMPARE(csr::pressureStatistics(m.charges[0]).count, 1);

    const QString appendix = csr::writeMeasurement(u"<note index=\"1\" title=\"N\" />"_s, m);
    QCOMPARE(appendix.count(u"ignored=\"true\""_s), 1);
    const auto back = csr::readMeasurement(appendix);
    QVERIFY(back);
    QCOMPARE(back->charges[0].shots.size(), std::size_t{3});
    QVERIFY(back->charges[0].shots[1].ignored);
    QVERIFY(!back->charges[0].shots[0].ignored);
    QCOMPARE(back->charges[0].shots[0].name, u"cold bore"_s);
    QCOMPARE(back->charges[0].shots[1].name, u"flyer & co"_s);

    auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(lf);
    lf->appendixXml = appendix;
    const auto own = csr::LoadFile::parse(lf->toXml(csr::FileFormat::Reload));
    QVERIFY(own);
    QCOMPARE(csr::readMeasurement(own->appendixXml)->charges[0].shots.size(), std::size_t{3});
    const auto exported = csr::LoadFile::parse(lf->toXml(csr::FileFormat::Original));
    QVERIFY(exported);
    QVERIFY(!exported->appendixXml.contains(u"ignored"_s));
    QVERIFY(exported->appendixXml.contains(u"<note"_s));
    const auto shots = csr::readMeasurement(exported->appendixXml)->charges[0].shots;
    QCOMPARE(shots.size(), std::size_t{2});
    QCOMPARE(shots[1].velocity_ms, 810.0);
    QCOMPARE(csr::withoutIgnoredShots(u"<note index=\"1\" />"_s), u"<note index=\"1\" />"_s);  // nothing to drop: unchanged
}

void CoreTest::simInputFromLoad()
{
    const auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(lf);
    const csr::SimInput in = csr::SimInput::fromLoad(*lf);
    QCOMPARE(in.startPosition_mm(), 46.6);  // 57 - 10.4
    QCOMPARE(in.effectiveMass_g(), 12.700586359951799 + 0.5 * 2.721554219989671);
    QCOMPARE(in.vivacityBa, 0.5814);
    QCOMPARE(in.startPressure_bar, 250.0);
}

// Measured on the original: the default coefficients make cold powder weaker and hot powder stronger; explicit
// coefficients act linearly with their own sign (a positive tcc raises the burn rate when cold).
void CoreTest::temperatureCoefficients()
{
    const auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(lf);
    const auto pmax = [&](double T, double tcc, double tch)
    {
        csr::SimInput in = csr::SimInput::fromLoad(*lf);
        in.temperature_C = T;
        in.coldCoeff = tcc;
        in.hotCoeff = tch;
        const csr::SimResult r = csr::simulate(in);
        return r.maxPressure_bar;
    };
    const double base = pmax(21, 0, 0);
    QVERIFY(pmax(-20, 0, 0) < base * 0.97);  // default: about -4 % when cold
    QVERIFY(pmax(60, 0, 0) > base * 1.05);   // and about +8 % when hot
    QVERIFY(pmax(-20, 0.0016, 0) > base);    // explicit positive tcc: slightly more pressure (the original does the same)
    QVERIFY(pmax(-20, -0.0476, 0) < base * 0.92);
    QVERIFY(pmax(60, 0, 0.0668) > base * 1.10);
    QCOMPARE_LT(std::abs(pmax(-20, 0.0016, 0) / base - 1.0), 0.01);  // ... but only slightly (original: +0.3 %)
    // as soon as one coefficient is set, a side with coefficient 0 has no effect at all (no fallback to the default)
    QCOMPARE(pmax(60, -0.0476, 0), base);
    QCOMPARE(pmax(-20, 0, 0.0668), base);
    QVERIFY(std::abs(pmax(-20, -0.0476, 0) / base - 1.0 + 0.098) < 0.01);  // original: -9.8 %
    QVERIFY(std::abs(pmax(60, 0, 0.0668) / base - 1.0 - 0.138) < 0.01);    // original: +13.8 %
}

// Measured on the original with fast powders (reference batch exp_ba*): the energy of the burnt powder reaches the
// gas over the first position steps, so the peak saturates with Ba and falls with the step length (barrel length).
// The covolume grows for powders of low material density; eta has no effect.
void CoreTest::fastPowdersAndCovolume()
{
    const auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(lf);
    const auto pmax = [&](double ba, double xe, double pc)
    {
        csr::SimInput in = csr::SimInput::fromLoad(*lf);
        in.vivacityBa = ba;
        in.barrelLength_mm = xe;
        in.density_kgm3 = pc;
        return csr::simulate(in).maxPressure_bar;
    };
    const double pc = csr::SimInput::fromLoad(*lf).density_kgm3;
    const double xe = csr::SimInput::fromLoad(*lf).barrelLength_mm;
    QCOMPARE_LT(std::abs(pmax(7.0, xe, pc) / pmax(3.5, xe, pc) - 1.0), 0.03);  // original: +0.3 %
    QCOMPARE_LT(pmax(3.0, 2400, pc), 0.85 * pmax(3.0, 150, pc));               // original: -24 %
    QCOMPARE_GT(pmax(1.2, xe, 980.0), 1.05 * pmax(1.2, xe, 1600.0));
    // the original ignores the covolume factor eta (a load with eta 1.2 gives the identical curve)
    csr::SimInput eta = csr::SimInput::fromLoad(*lf);
    eta.covolumeEta = 1.2;
    QCOMPARE(csr::simulate(eta).maxPressure_bar, csr::simulate(csr::SimInput::fromLoad(*lf)).maxPressure_bar);
}

// "Invalid input" says which input is wrong; a JSON file that is not a reference run says so, not "no error occurred".
void CoreTest::invalidInputNamesTheField()
{
    auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(lf);
    const csr::SimInput good = csr::SimInput::fromLoad(*lf);
    QCOMPARE(csr::simulate(good).invalidField, csr::InvalidField::None);
    csr::SimInput in = good;
    in.barrelLength_mm = 0.0;
    csr::SimResult r = csr::simulate(in);
    QCOMPARE(r.status, csr::SimStatus::InvalidInput);
    QCOMPARE(r.invalidField, csr::InvalidField::BarrelLength);
    in = good;
    in.charge_g = 0.0;
    QCOMPARE(csr::simulate(in).invalidField, csr::InvalidField::Charge);
    in = good;
    in.caseVolume_cm3 = 0.0;
    QCOMPARE(csr::simulate(in).invalidField, csr::InvalidField::CaseVolume);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QFile f(dir.filePath(u"array.json"_s));
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("[1, 2]");
    f.close();
    QString error;
    QVERIFY(!csr::readReferenceRun(f.fileName(), &error));
    QVERIFY(error.contains(u"reference run"_s));
}

void CoreTest::chargeTooHighIsRejected()
{
    auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(lf);
    lf->propellant.set(u"mc", 4.35);  // 1.06 g/cm3 > bulk density 0.89 g/cm3 (the original reports invalidData)
    const csr::SimResult r = csr::simulate(csr::SimInput::fromLoad(*lf));
    QCOMPARE(r.status, csr::SimStatus::ChargeTooHigh);
    QVERIFY(r.points.empty());
}

// The original's implicit momentum rule: 0.5*m'*(v1^2 - v0^2) = A*dx*p1, exactly, for every step.
void CoreTest::solverMatchesMomentumRule()
{
    const auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(lf);
    const csr::SimInput in = csr::SimInput::fromLoad(*lf);
    const csr::SimResult r = csr::simulate(in);
    QVERIFY(r.ok());
    QCOMPARE(r.points.size(), std::size_t{2000});
    QCOMPARE(r.points.front().x_mm, 46.6);
    QCOMPARE(r.points.front().p_bar, 250.0);
    const double dx = (r.points[1].x_mm - r.points[0].x_mm) * 1e-3;
    QVERIFY(std::abs(dx - (600.0 - 46.6) / 2000 * 1e-3) < 1e-12);
    const double m = in.effectiveMass_g() * 1e-3;
    const double A = in.boreArea_mm2 * 1e-6;
    for (std::size_t i = 1; i < r.points.size(); ++i)
    {
        const double dK = 0.5 * m * (std::pow(r.points[i].v_ms, 2) - std::pow(r.points[i - 1].v_ms, 2));
        const double W = A * dx * r.points[i].p_bar * 1e5;
        QVERIFY2(std::abs(dK / W - 1.0) < 1e-6, qPrintable(u"step %1"_s.arg(i)));
    }
    // sanity: monotonic travel, bounded burn fraction
    QVERIFY(std::ranges::is_sorted(r.points, {}, &csr::SimPoint::x_mm));
    QVERIFY(std::ranges::all_of(r.points, [](const csr::SimPoint &p) { return p.z >= 0.0 && p.z <= 1.0; }));
}

void CoreTest::optimalBarrelTimeNodes()
{
    // Long's worked example: 24 inch, node 4 -> 1.101 ms; values of the original's results (barrel 600 mm and 150 mm)
    QVERIFY(std::abs(csr::obtTime_ms(4.0, 24.0 * 25.4) - 1.101) < 1e-3);
    QVERIFY(std::abs(csr::obtTime_ms(2.0, 600.0) - 0.881322233646457) < 1e-6);
    QVERIFY(std::abs(csr::obtTime_ms(2.5, 600.0) - 0.932184707044095) < 1e-6);
    QVERIFY(std::abs(csr::obtTime_ms(9.5, 150.0) - 0.41544) < 1e-5);
    // nearest node, half nodes optional, none without a barrel
    const auto node = csr::nearestObtNode(0.8889, 600.0);
    QVERIFY(node);
    QCOMPARE(node->node, 2.0);
    const auto whole = csr::nearestObtNode(0.9322, 600.0, false);
    QVERIFY(whole);
    QCOMPARE(whole->node, 2.0);
    QVERIFY(!csr::nearestObtNode(0.9, 0.0));
    const auto top = csr::nearestObtNode(9.0, 600.0);
    QVERIFY(top);
    QCOMPARE(top->node, csr::kObtMaxNode);
    // the load's results carry the bullet lead time and the node
    const auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(lf);
    const csr::SimResult r = csr::simulate(csr::SimInput::fromLoad(*lf));
    QVERIFY(r.ok());
    QVERIFY(r.bulletLeadTime_ms > 0.0 && r.bulletLeadTime_ms < 1.1 * r.muzzleTime_ms);
    QVERIFY(r.optimalBarrelNode >= 0.0 && r.optimalBarrelTime_ms > 0.0);
}

void CoreTest::derivedOutputsMatchReference_data()
{
    QTest::addColumn<QString>("name");
    for (const char *n : {"base", "cal_04", "cal_12", "cal_20", "cal_29", "cal_35", "pw_562", "pw_198", "sebert_1.0", "xe_400"})
        QTest::newRow(n) << QString::fromLatin1(n);
}

// Outputs derived from the simulation (friction, IPSC, impulses, recoil) against the original's own values.
void CoreTest::derivedOutputsMatchReference()
{
    QFETCH(QString, name);
    const QString src = QStringLiteral(CSR_SOURCE_DIR);
    const auto ref = csr::readReferenceRun(u"%1/reference/results/exp_%2.json"_s.arg(src, name));
    const auto lf = csr::LoadFile::read(u"%1/tools/GRTRef/jobs_all/exp_%2.grtload"_s.arg(src, name));
    if (!ref || !lf) QSKIP("reference data not available");
    const csr::SimResult r = csr::simulate(csr::SimInput::fromLoad(*lf));
    QVERIFY(r.ok());
    const auto rel = [](double mine, double theirs) { return std::abs(mine / theirs - 1.0); };

    // exact relations: they only depend on the muzzle velocity, which the solver gets within ~2 %
    QVERIFY(rel(r.ipscFactor, ref->number(u"IPSCFaktor"_s)) < 0.04);
    QVERIFY(rel(r.mipFactor / r.ipscFactor, ref->number(u"MIPFaktor"_s) / ref->number(u"IPSCFaktor"_s)) < 1e-3);
    QVERIFY(rel(r.projectileImpulse_Ns, ref->number(u"RecoilImpulseProjectile"_s)) < 0.04);
    QVERIFY(rel(r.muzzleFrictionEnergy_J, ref->number(u"MuzzleEfriction"_s)) < 0.02);  // purely geometric
    QVERIFY(rel(r.recoilImpulse_Ns, ref->number(u"RecoilImpulse"_s)) < 0.06);
    // depends on the burnt fraction at the muzzle, which the solver still overestimates for partly burnt loads
    QVERIFY(rel(r.propellantEnergy_J, ref->number(u"Eprop"_s)) < 0.15);
}

// Values shown on the original's main screen for its 8x57 IS / N130 load (screenshot main.png):
// case volume 63.30 grain H2O, seating depth 10.90 mm, charge 34.00 grain, bulk density 870 kg/m3,
// twist 240 mm  ->  eff. case volume 3.5688 cm3, load ratio 71.0 %, rotation 165.3k/min at 661.2 m/s.
void CoreTest::ratiosMatchTheOriginalsScreen()
{
    auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(lf);
    lf->caliber.set(u"casevol", 63.30 * csr::kGrainToGram);
    lf->projectile.set(u"gdepth", 10.9);
    lf->propellant.set(u"mc", 34.0 * csr::kGrainToGram);
    lf->propellant.set(u"pcd", 870.0);
    const csr::SimResult r = csr::simulate(csr::SimInput::fromLoad(*lf));
    QVERIFY(r.ok());
    QVERIFY(std::abs(r.effectiveCaseVolume_cm3 - 3.5688) < 0.001);
    QVERIFY(std::abs(r.loadRatio - 0.710) < 0.001);
    QVERIFY(std::abs(r.muzzleRpm - r.muzzleVelocity_ms / 0.240 * 60.0) < 1e-6);
    QVERIFY(r.indexZ1 > 0 && r.indexZ1 < r.indexZ2);
    QVERIFY(r.indexEnergy95 > r.indexPmax);
    const std::vector<double> viv = csr::vivacityCurve(csr::SimInput::fromLoad(*lf));
    QCOMPARE(viv.size(), std::size_t{101});
    QVERIFY(std::ranges::all_of(viv, [](double v) { return v > 0.0; }));
}

// Flat base: the whole seated cylinder displaces volume. Boat tail: the cone is missing from it, so more
// volume is left. Hollow base: the cavity is extra volume. Diameters A and B define the cone.
void CoreTest::bulletBaseTypesChangeTheChamberVolume()
{
    auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(lf);
    const auto effective = [&](int type)
    {
        lf->projectile.set(u"gTailType", static_cast<double>(type));
        return csr::simulate(csr::SimInput::fromLoad(*lf)).effectiveCaseVolume_cm3;
    };
    const double flat = effective(0), hollow = effective(1), boat = effective(2);
    const double dBul = lf->projectile.number(u"Dbul"), depth = lf->projectile.number(u"gdepth");
    QVERIFY(std::abs(flat - (lf->caliber.number(u"casevol") - M_PI / 4 * dBul * dBul * depth * 1e-3)) < 1e-6);
    // cone between A = 8.2 mm and B = 6.8 mm over 5.1 mm
    const double R = 4.1, r = 3.4, h = 5.1;
    const double cone = M_PI * h / 3.0 * (R * R + R * r + r * r) * 1e-3;  // cm3
    const double cylinder = M_PI * R * R * h * 1e-3;
    QVERIFY(std::abs(hollow - (flat + cone)) < 1e-6);
    QVERIFY(std::abs(boat - (flat + cylinder - cone)) < 1e-6);
    // seated only part of the tail: the frustum inside the case counts, not the full cone
    const double partial = 0.4 * h;
    const double casevol = lf->caliber.number(u"casevol");
    lf->projectile.set(u"gdepth", partial);
    const double flatP = effective(0), hollowP = effective(1), boatP = effective(2);
    const double rb = r + (R - r) * partial / h;  // boat tail: B at the base, widening to A at h
    const double boatPart = M_PI * partial / 3.0 * (r * r + r * rb + rb * rb) * 1e-3;
    const double rh = R + (r - R) * partial / h;  // hollow base: A at the opening, narrowing to B at h
    const double cavityPart = M_PI * partial / 3.0 * (R * R + R * rh + rh * rh) * 1e-3;
    QVERIFY(std::abs(flatP - (casevol - M_PI / 4 * dBul * dBul * partial * 1e-3)) < 1e-6);
    QVERIFY(std::abs(boatP - (casevol - boatPart)) < 1e-6);
    QVERIFY(std::abs(hollowP - (flatP + cavityPart)) < 1e-6);
    QVERIFY(boat > flat && hollow > flat);
    // with the whole tail inside the case the order of A and B does not matter
    lf->projectile.set(u"gdepth", depth);
    const QString a = lf->projectile.text(u"gTailDiaA"), b = lf->projectile.text(u"gTailDiaB");
    lf->projectile.set(u"gTailDiaA", b);
    lf->projectile.set(u"gTailDiaB", a);
    QVERIFY(std::abs(effective(1) - hollow) < 1e-6);
}

void CoreTest::ladderStepsDescendFromTheSelectedCharge()
{
    auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(lf);
    const double mc = lf->propellant.number(u"mc");
    lf->propellant.set(u"laddercnt", 4.0);
    lf->propellant.set(u"laddermc", 0.2);
    const auto ladder = csr::simulateLadder(csr::SimInput::fromLoad(*lf));
    QCOMPARE(ladder.size(), std::size_t{4});
    for (std::size_t i = 0; i < ladder.size(); ++i)
    {
        QVERIFY(ladder[i].result.ok());
        QVERIFY(std::abs(ladder[i].charge_g - (mc - 0.2 * static_cast<double>(i))) < 1e-12);
    }
    // less powder, less pressure and less speed
    for (std::size_t i = 1; i < ladder.size(); ++i)
    {
        QVERIFY(ladder[i].result.maxPressure_bar < ladder[i - 1].result.maxPressure_bar);
        QVERIFY(ladder[i].result.muzzleVelocity_ms < ladder[i - 1].result.muzzleVelocity_ms);
    }
    // step 0 is exactly the single simulation of the selected charge
    const csr::SimResult single = csr::simulate(csr::SimInput::fromLoad(*lf));
    QCOMPARE(ladder[0].result.maxPressure_bar, single.maxPressure_bar);
}

void CoreTest::ladderEdgeCases()
{
    auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(lf);
    const double mc = lf->propellant.number(u"mc");
    // 1 (or 0) means "no ladder": a single curve
    lf->propellant.set(u"laddercnt", 1.0);
    lf->propellant.set(u"laddermc", 0.2);
    QCOMPARE(csr::simulateLadder(csr::SimInput::fromLoad(*lf)).size(), std::size_t{1});
    // no step size: nothing to step
    lf->propellant.set(u"laddercnt", 5.0);
    lf->propellant.set(u"laddermc", 0.0);
    QCOMPARE(csr::simulateLadder(csr::SimInput::fromLoad(*lf)).size(), std::size_t{1});
    // more than 10 steps are clamped
    lf->propellant.set(u"laddercnt", 25.0);
    lf->propellant.set(u"laddermc", 0.01);
    QCOMPARE(csr::simulateLadder(csr::SimInput::fromLoad(*lf)).size(), std::size_t{csr::kMaxLadderSteps});
    // steps that would leave no powder are dropped
    lf->propellant.set(u"laddercnt", 10.0);
    lf->propellant.set(u"laddermc", mc / 3.5);
    const auto ladder = csr::simulateLadder(csr::SimInput::fromLoad(*lf));
    QCOMPARE(ladder.size(), std::size_t{4});  // mc, 2.5/3.5 mc, 1.5/3.5 mc, 0.5/3.5 mc
    QVERIFY(ladder.back().charge_g > 0.0);
    // counts out of the int range (or not a number) must not be undefined behaviour
    lf->propellant.set(u"laddercnt", u"1e300"_s);
    QCOMPARE(csr::simulateLadder(csr::SimInput::fromLoad(*lf)).size(), std::size_t{4});
    lf->propellant.set(u"laddercnt", u"-1e300"_s);
    QCOMPARE(csr::simulateLadder(csr::SimInput::fromLoad(*lf)).size(), std::size_t{1});
}

// "nan" and "inf" are numbers for QString::toDouble: they must not reach the model.
void CoreTest::nonFiniteInputIsRejected()
{
    QVERIFY(!csr::parseFinite(u"nan"_s));
    QVERIFY(!csr::parseFinite(u"inf"_s));
    QVERIFY(!csr::parseFinite(u"-inf"_s));
    QCOMPARE(csr::parseFinite(u"1.5"_s).value_or(0.0), 1.5);
    QVERIFY(!csr::units::parseToBase(u"nan"_s, csr::units::unitsOf(csr::units::Quantity::Length).front()));
    QVERIFY(!csr::units::parseToBase(u"inf"_s, csr::units::unitsOf(csr::units::Quantity::Length).front()));
    QCOMPARE(csr::toIntClamped(std::nan(""), 0, 2), 0);
    QCOMPARE(csr::toIntClamped(1e300, 0, 2), 2);
    QCOMPARE(csr::toIntClamped(-1e300, 0, 2), 0);
    QCOMPARE(csr::toIntClamped(1.7, 0, 2), 1);

    auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(lf);
    const double z1 = lf->propellant.number(u"z1");
    lf->propellant.set(u"z1", u"nan"_s);
    lf->propellant.set(u"gTailType", u"nan"_s);
    QCOMPARE(lf->propellant.number(u"z1", -1.0), -1.0);  // the fallback, not NaN
    const csr::SimInput in = csr::SimInput::fromLoad(*lf);
    QCOMPARE(in.z1, 0.0);
    QVERIFY(z1 > 0.0);

    // a non-finite value given to the solver directly gives no result instead of NaN curves
    csr::SimInput bad = csr::SimInput::fromLoad(*csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload")));
    QVERIFY(csr::simulate(bad).ok());
    bad.a0 = std::numeric_limits<double>::quiet_NaN();
    QVERIFY(!csr::simulate(bad).ok());
    bad.a0 = 0.5;
    bad.caseVolume_cm3 = std::numeric_limits<double>::infinity();
    QVERIFY(!csr::simulate(bad).ok());
    bad.caseVolume_cm3 = 4.0;
    bad.bulletJump_mm = std::numeric_limits<double>::quiet_NaN();  // the jump goes into the chamber volume of both models
    QVERIFY(!csr::simulate(bad).ok());
    QVERIFY(!csr::simulate(bad, csr::calibrationFor(csr::CalibrationProfile::Physical)).ok());
    bad.bulletJump_mm = 0.0;
    bad.physicalBurn = csr::PhysicalBurn{.Ba = std::numeric_limits<double>::quiet_NaN(), .a0 = 0.5, .z1 = 0.3, .z2 = 0.7};
    QVERIFY(!csr::simulate(bad, csr::calibrationFor(csr::CalibrationProfile::Physical)).ok());
}

// Every load the original rejected as "charge too high" is rejected here, and no accepted load is.
void CoreTest::chargeRuleMatchesTheOriginal()
{
    const QDir results(QStringLiteral(CSR_SOURCE_DIR "/reference/results"));
    const QDir jobs(QStringLiteral(CSR_SOURCE_DIR "/tools/GRTRef/jobs_all"));
    int rejected = 0, accepted = 0;
    for (const QFileInfo &fi : results.entryInfoList({u"exp_*.json"_s}, QDir::Files))
    {
        const QString name = fi.completeBaseName().mid(4);
        const auto ref = csr::readReferenceRun(fi.absoluteFilePath());
        const auto lf = csr::LoadFile::read(jobs.filePath(u"exp_%1.grtload"_s.arg(name)));
        if (!ref || !lf || ref->stale) continue;
        const bool tooHigh = ref->summary.value(u"PropellantChargeTooHigh"_s).toString() == u"true"_s;
        if (ref->points.empty() && !tooHigh) continue;  // e.g. the first job of a batch, read too early
        const csr::SimResult r = csr::simulate(csr::SimInput::fromLoad(*lf));
        if (tooHigh)
        {
            QVERIFY2(r.status == csr::SimStatus::ChargeTooHigh, qPrintable(name));
            ++rejected;
        }
        else
        {
            QVERIFY2(r.ok(), qPrintable(name));
            ++accepted;
        }
    }
    if (rejected + accepted == 0) QSKIP("reference data not available");
    QVERIFY(rejected >= 5);
    QVERIFY(accepted >= 50);
}

void CoreTest::solverVersusReference_data()
{
    QTest::addColumn<QString>("name");
    QTest::addColumn<double>("pTol");  // relative tolerance on max pressure
    QTest::addColumn<double>("vTol");  // relative tolerance on muzzle velocity
    // Provisional model: tolerances are loose and meant to be tightened as the solver improves.
    for (const char *n : {"base", "mc_x0.8", "mc_x1.2", "mp_x0.5", "mp_x2.0", "sebert_0.0", "sebert_1.0", "xe_400", "xe_1000", "pw_562",
                          "pw_599", "pw_675"})
        QTest::newRow(n) << QString::fromLatin1(n) << 0.10 << 0.035;
    // other cartridges (case volumes 1.2 .. 13.7 cm3, bore areas 24 .. 130 mm2)
    for (const char *n : {"cal_04", "cal_08", "cal_12", "cal_16", "cal_20", "cal_24", "cal_29", "cal_31", "cal_35"})
        QTest::newRow(n) << QString::fromLatin1(n) << 0.15 << 0.05;
}

void CoreTest::solverVersusReference()
{
    QFETCH(QString, name);
    QFETCH(double, pTol);
    QFETCH(double, vTol);
    const QString src = QStringLiteral(CSR_SOURCE_DIR);
    const auto ref = csr::readReferenceRun(u"%1/reference/results/exp_%2.json"_s.arg(src, name));
    const auto lf = csr::LoadFile::read(u"%1/tools/GRTRef/jobs_all/exp_%2.grtload"_s.arg(src, name));
    if (!ref || !lf) QSKIP("reference data not available");

    const csr::SimResult r = csr::simulate(csr::SimInput::fromLoad(*lf));
    QVERIFY(r.ok());
    const double refP = ref->number(u"MaxPressure"_s), refV = ref->number(u"MuzzleVelocity"_s);
    const double pErr = r.maxPressure_bar / refP - 1.0;
    const double vErr = r.muzzleVelocity_ms / refV - 1.0;
    qInfo().noquote() << QStringLiteral("%1: pmax %2 vs %3 bar (%4%)  vmuz %5 vs %6 m/s (%7%)")
                             .arg(name)
                             .arg(r.maxPressure_bar, 0, 'f', 0)
                             .arg(refP, 0, 'f', 0)
                             .arg(100 * pErr, 0, 'f', 1)
                             .arg(r.muzzleVelocity_ms, 0, 'f', 1)
                             .arg(refV, 0, 'f', 1)
                             .arg(100 * vErr, 0, 'f', 1);
    QVERIFY(std::abs(pErr) < pTol);
    QVERIFY(std::abs(vErr) < vTol);
}

void CoreTest::databaseOpensPlainFile()
{
    const QString dbPath = QStringLiteral(CSR_SOURCE_DIR "/tools/GordonsReloadingTool.plain.db");
    if (!QFile::exists(dbPath)) QSKIP("plain database not available");
    csr::Database db;
    QString err;
    QTemporaryDir own;
    QVERIFY2(db.open(dbPath, own.filePath(u"own.db"_s), &err), qPrintable(err));
    QVERIFY(db.hasOriginal());
    QCOMPARE(db.path(), dbPath);
    QVERIFY(db.count(csr::Table::Propellant) > 600);
    QVERIFY(db.count(csr::Table::Projectile) > 5000);
    QVERIFY(db.count(csr::Table::Caliber) > 500);
    const auto rec = db.record(csr::Table::Propellant, 1);
    QVERIFY(rec);
    QCOMPARE(rec->value(u"mname"_s).toString(), u"Accurate"_s);
    QVERIFY(!db.record(csr::Table::Propellant, -5));
}

// New records go into the own database; searching sees one database with the original's records and the own ones.
void CoreTest::ownDatabaseTakesNewRecords()
{
    const QString dbPath = QStringLiteral(CSR_SOURCE_DIR "/tools/GordonsReloadingTool.plain.db");
    if (!QFile::exists(dbPath)) QSKIP("plain database not available");
    QTemporaryDir dir;
    const QString ownPath = dir.filePath(u"sub/own.db"_s);
    csr::Database db;
    QString err;
    QVERIFY2(db.open(dbPath, ownPath, &err), qPrintable(err));
    QVERIFY(QFile::exists(ownPath));
    const int before = db.count(csr::Table::Propellant);
    QCOMPARE(db.ownCount(csr::Table::Propellant), 0);

    const auto id = db.insert(csr::Table::Propellant, {{u"mname"_s, u"Own"_s}, {u"pname"_s, u"Test powder"_s}, {u"Ba"_s, 0.61}}, &err);
    QVERIFY2(id, qPrintable(err));
    QVERIFY(csr::Database::isOwnId(*id));
    QCOMPARE(*id, csr::Database::kOwnIdBase);
    QCOMPARE(db.count(csr::Table::Propellant), before + 1);
    QCOMPARE(db.ownCount(csr::Table::Propellant), 1);
    auto rec = db.record(csr::Table::Propellant, *id);
    QVERIFY(rec);
    QCOMPARE(rec->value(u"pname"_s).toString(), u"Test powder"_s);
    QCOMPARE(rec->value(u"Ba"_s).toDouble(), 0.61);
    QCOMPARE(rec->value(u"geloescht"_s).toInt(), 0);
    QVERIFY(!rec->value(u"cdate"_s).toString().isEmpty());
    QCOMPARE(db.columns(csr::Table::Propellant).size() + 1, rec->size());  // + "source"
    QCOMPARE(rec->value(u"source"_s).toString(), u"own"_s);
    QCOMPARE(db.record(csr::Table::Propellant, 1)->value(u"source"_s).toString(), u"original"_s);

    // a query over the table sees both databases
    QSqlQuery q(db.handle());
    QVERIFY(q.exec(u"SELECT count(*) FROM propellant WHERE mname IN ('Own', 'Accurate')"_s) && q.next());
    QVERIFY(q.value(0).toInt() > 1);

    QVERIFY(db.update(csr::Table::Propellant, *id, {{u"Ba"_s, 0.7}}, &err));
    QCOMPARE(db.record(csr::Table::Propellant, *id)->value(u"Ba"_s).toDouble(), 0.7);
    // the original stays untouched
    QVERIFY(!db.update(csr::Table::Propellant, 1, {{u"Ba"_s, 9.0}}));
    QVERIFY(!QSqlQuery(db.handle()).exec(u"UPDATE csr.propellant SET Ba = 9 WHERE id = 1"_s));
    QVERIFY(db.record(csr::Table::Propellant, 1)->value(u"Ba"_s).toDouble() < 9.0);

    // ids keep counting in the own range, and the records survive reopening
    const auto second = db.insert(csr::Table::Propellant, {{u"pname"_s, u"Second"_s}});
    QCOMPARE(*second, csr::Database::kOwnIdBase + 1);
    QVERIFY(db.remove(csr::Table::Propellant, *second));
    QCOMPARE(db.count(csr::Table::Propellant), before + 1);
    db.close();
    QVERIFY(db.open(dbPath, ownPath));
    QCOMPARE(db.record(csr::Table::Propellant, *id)->value(u"pname"_s).toString(), u"Test powder"_s);
    QCOMPARE(db.count(csr::Table::Propellant), before + 1);
}

void CoreTest::ownDatabaseWorksWithoutTheOriginal()
{
    QTemporaryDir dir;
    csr::Database db;
    QVERIFY(db.open({}, dir.filePath(u"own.db"_s)));
    QVERIFY(db.isOpen());
    QVERIFY(!db.hasOriginal());
    QCOMPARE(db.count(csr::Table::Caliber), 0);
    QVERIFY(db.columns(csr::Table::Caliber).contains(u"cipname"_s));
    QVERIFY(db.insert(csr::Table::Caliber, {{u"cipname"_s, u"Own caliber"_s}}));
    QCOMPARE(db.count(csr::Table::Caliber), 1);

    // an unusable original (missing, or encrypted = not a database) is reported, the own database stays usable
    QString err;
    QVERIFY(!db.open(dir.filePath(u"missing.db"_s), dir.filePath(u"own.db"_s), &err));
    QVERIFY(!err.isEmpty());
    QVERIFY(db.isOpen());
    QCOMPARE(db.count(csr::Table::Caliber), 1);
    QFile junk(dir.filePath(u"encrypted.db"_s));
    QVERIFY(junk.open(QIODevice::WriteOnly));
    junk.write(QByteArray(4096, '\x5a'));
    junk.close();
    QVERIFY(!db.open(junk.fileName(), dir.filePath(u"own.db"_s), &err));
    QVERIFY(db.isOpen());
    QVERIFY(!db.hasOriginal());
    QCOMPARE(db.count(csr::Table::Caliber), 1);
}

// The columns are NOT NULL: missing values, null strings and NaN become the column's empty value.
void CoreTest::ownDatabaseNeverStoresNull()
{
    QTemporaryDir dir;
    csr::Database db;
    QVERIFY(db.open({}, dir.filePath(u"own.db"_s)));
    QString err;
    const auto id = db.insert(
        csr::Table::Propellant,
        {{u"pname"_s, u"Test"_s}, {u"Ba"_s, std::numeric_limits<double>::quiet_NaN()}, {u"mname"_s, QVariant()}, {u"lotid"_s, QString()}},
        &err);
    QVERIFY2(id, qPrintable(err));
    auto r = db.record(csr::Table::Propellant, *id);
    QVERIFY(r);
    QCOMPARE(r->value(u"Ba"_s).toDouble(), 0.0);
    QCOMPARE(r->value(u"mname"_s).toString(), QString());
    QVERIFY2(db.update(csr::Table::Propellant, *id,
                       {{u"Qex"_s, std::numeric_limits<double>::infinity()}, {u"mname"_s, QVariant()}, {u"descr"_s, QString()}}, &err),
             qPrintable(err));
    r = db.record(csr::Table::Propellant, *id);
    QCOMPARE(r->value(u"Qex"_s).toDouble(), 0.0);
    QCOMPARE(r->value(u"pname"_s).toString(), u"Test"_s);
}

// The project's records (JSON files in data/) appear in the one database, read-only, in their own id range.
void CoreTest::projectRecordsArePartOfTheDatabase()
{
    QTemporaryDir dir;
    QDir().mkpath(dir.filePath(u"data/propellants"_s));
    QDir().mkpath(dir.filePath(u"data/calibers"_s));
    QDir().mkpath(dir.filePath(u"data/projectiles"_s));
    const auto write = [&](const QString &name, const QByteArray &text)
    {
        QFile f(dir.filePath(u"data/"_s + name));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(text);
    };
    write(u"propellants/acme-p1.json"_s, R"({"mname": "Acme", "pname": "P1", "Ba": 0.6, "Qex": 3900, "k": 1.22, "a0": 1.1,
        "z1": 0.45, "z2": 0.8, "pc": 1600, "pcd": 900, "pt": 21, "Qlty": 0.65})");
    write(u"propellants/broken.json"_s, R"({"mname": "Acme", "pname": "P2", "Ba": "fast", "Qex": 3900})");
    write(u"propellants/not-json.json"_s, "this is not json");
    write(u"calibers/unknown-column.json"_s, R"({"cipname": "X", "L3": 50, "V": 60, "colour": "red"})");
    // projectiles: one file per manufacturer with an array of records; a bad record does not cost the others
    write(u"projectiles/acme.json"_s, R"([{"mname": "Acme", "pname": "B1", "gdia": 7.82, "glen": 30, "gValid": true, "gmass": 150},
        {"mname": "Acme", "pname": "B2", "gdia": 7.82, "glen": "long", "gmass": 168},
        {"mname": "Acme", "pname": "B3", "gdia": 7.82, "glen": 33, "gmass": 180, "gmaterial": "lead"},
        {"mname": "Acme", "pname": "B4", "gdia": 7.82, "glen": 33, "gValid": 1, "gmass": 180},
        {"mname": "Acme", "pname": "B5", "gdia": 7.82, "glen": 33, "gmass": 180, "gmaterial": "steel"}])");

    csr::Database::setProjectDataLocation(dir.filePath(u"data"_s));
    csr::Database db;
    QString err;
    QVERIFY2(db.open({}, dir.filePath(u"own.db"_s), &err), qPrintable(err));
    QCOMPARE(db.projectCount(csr::Table::Propellant), 1);
    QCOMPARE(db.projectCount(csr::Table::Caliber), 0);
    QCOMPARE(db.projectCount(csr::Table::Projectile), 2);
    QCOMPARE(db.record(csr::Table::Projectile, csr::Database::kProjectIdBase + 1)->value(u"pname"_s).toString(), u"B3"_s);  // file order
    QVERIFY(db.record(csr::Table::Projectile, csr::Database::kProjectIdBase)->value(u"gValid"_s).toBool());
    QVERIFY(!db.record(csr::Table::Projectile, csr::Database::kProjectIdBase + 1)->value(u"gValid"_s).toBool());  // not in the file
    QCOMPARE(db.record(csr::Table::Projectile, csr::Database::kProjectIdBase + 1)->value(u"gmaterial"_s).toString(), u"lead"_s);
    QCOMPARE(db.record(csr::Table::Projectile, csr::Database::kProjectIdBase)->value(u"gmaterial"_s).toString(), QString());  // jacketed
    QCOMPARE(db.count(csr::Table::Propellant), 1);
    const auto rec = db.record(csr::Table::Propellant, csr::Database::kProjectIdBase);
    QVERIFY(rec);
    QVERIFY(csr::Database::isProjectId(csr::Database::kProjectIdBase));
    QVERIFY(!csr::Database::isOwnId(csr::Database::kProjectIdBase));
    QCOMPARE(rec->value(u"pname"_s).toString(), u"P1"_s);
    QCOMPARE(rec->value(u"Ba"_s).toDouble(), 0.6);
    QCOMPARE(rec->value(u"source"_s).toString(), u"project"_s);
    QCOMPARE(rec->value(u"lotid"_s).toString(), QString());  // not in the file: empty
    // the bad files are reported with their problem
    const QString errors = db.projectErrors().join(u'\n');
    QVERIFY2(errors.contains(u"propellants/broken.json: \"Ba\" must be a number"_s), qPrintable(errors));
    QVERIFY(errors.contains(u"propellants/not-json.json"_s));
    QVERIFY(errors.contains(u"calibers/unknown-column.json: unknown column \"colour\""_s));
    QVERIFY2(errors.contains(u"projectiles/acme.json #2 (B2): \"glen\" must be a number"_s), qPrintable(errors));
    QVERIFY(errors.contains(u"projectiles/acme.json #4 (B4): \"gValid\" must be true or false"_s));
    QVERIFY(errors.contains(u"projectiles/acme.json #5 (B5): \"gmaterial\" must be empty (jacketed) or \"lead\""_s));
    // read-only; a copy becomes an own record
    QVERIFY(!db.update(csr::Table::Propellant, csr::Database::kProjectIdBase, {{u"Ba"_s, 0.7}}));
    QVERIFY(!db.remove(csr::Table::Propellant, csr::Database::kProjectIdBase));
    QCOMPARE(*db.insert(csr::Table::Propellant, *rec), csr::Database::kOwnIdBase);
    QCOMPARE(db.count(csr::Table::Propellant), 2);
    // a caliber without CIP dates keeps them empty (no "today"); own bullets export without a false warning (0 / 1 as true / false)
    const auto capra = db.insert(csr::Table::Caliber, {{u"cipname"_s, u"No dates"_s}});
    QVERIFY(capra);
    QCOMPARE(db.record(csr::Table::Caliber, *capra)->value(u"ciprevdate"_s).toString(), QString());
    QCOMPARE(db.record(csr::Table::Caliber, *capra)->value(u"cipdate"_s).toString(), QString());
    const auto bulletSchema = db.schema(csr::Table::Projectile);
    const QVariantMap bullet{{u"mname"_s, u"Acme"_s}, {u"pname"_s, u"B"_s}, {u"gValid"_s, 1}, {u"glen"_s, 20.0}, {u"gdia"_s, 7.82}};
    QVERIFY(!csr::projectdata::check(csr::Table::Projectile, csr::projectdata::asWritten(bullet, bulletSchema), bulletSchema)
                 .join(u' ')
                 .contains(u"gValid"_s));
    QVERIFY(csr::projectdata::check(csr::Table::Projectile, bullet, bulletSchema).join(u' ').contains(u"gValid"_s));

    // an exported record is a valid project file again (round trip), with a readable name
    const auto schema = db.schema(csr::Table::Propellant);
    QVariantMap own = *db.record(csr::Table::Propellant, csr::Database::kOwnIdBase);
    own.insert(u"lotid"_s, u"Lot 7/2024"_s);
    const QByteArray json = csr::projectdata::toJson(own, schema);
    QVERIFY(!json.contains("\"id\""));
    QVERIFY(!json.contains("geloescht"));
    QVERIFY(json.indexOf("\"mname\"") < json.indexOf("\"Ba\""));  // schema order, one column per line
    QCOMPARE(csr::projectdata::fileName(csr::Table::Propellant, own), u"acme-p1-lot-7-2024.json"_s);
    write(u"propellants/"_s + csr::projectdata::fileName(csr::Table::Propellant, own), json);
    const csr::projectdata::Loaded again = csr::projectdata::load(dir.filePath(u"data"_s), csr::Table::Propellant, schema);
    QCOMPARE(again.records.size(), std::size_t{2});
    const auto exported = std::ranges::find_if(again.records, [](const QVariantMap &r) { return r.value(u"lotid"_s) == u"Lot 7/2024"_s; });
    QVERIFY(exported != again.records.end());
    QCOMPARE(exported->value(u"Ba"_s).toDouble(), 0.6);
    QCOMPARE(exported->value(u"pname"_s).toString(), u"P1"_s);
    QCOMPARE(exported->value(u"Qlty"_s).toDouble(), 0.65);  // the fit quality

    // the model needs plausible values
    QVariantMap bad = *exported;
    bad.insert(u"z1"_s, 0.9);
    QVERIFY(csr::projectdata::check(csr::Table::Propellant, bad, schema).join(u' ').contains(u"z1 < z2"_s));
    QVariantMap badQuality = *exported;
    for (const double q : {-0.1, 1.5})
    {
        badQuality.insert(u"Qlty"_s, q);
        QVERIFY(csr::projectdata::check(csr::Table::Propellant, badQuality, schema).join(u' ').contains(u"Qlty"_s));
    }
    csr::Database::setProjectDataLocation(u":/data"_s);
}

// Own records of the version before the project records had ids from 1,000,000 on: they move to the own range.
void CoreTest::ownRecordsOfOlderVersionsMoveUp()
{
    QTemporaryDir dir;
    const QString own = dir.filePath(u"own.db"_s);
    {
        csr::Database db;
        QVERIFY(db.open({}, own));
        QVERIFY(db.insert(csr::Table::Caliber, {{u"cipname"_s, u"Old"_s}}));
        QVERIFY(QSqlQuery(db.handle()).exec(u"UPDATE main.caliber SET id = 1000004"_s));
        QVERIFY(QSqlQuery(db.handle()).exec(u"UPDATE main.sqlite_sequence SET seq = 1000004 WHERE name = 'caliber'"_s));
    }
    csr::Database db;
    QVERIFY(db.open({}, own));
    QVERIFY(!db.record(csr::Table::Caliber, 1000004));
    const auto moved = db.record(csr::Table::Caliber, csr::Database::kOwnIdBase + 4);
    QVERIFY(moved);
    QCOMPARE(moved->value(u"cipname"_s).toString(), u"Old"_s);
    QCOMPARE(*db.insert(csr::Table::Caliber, {{u"cipname"_s, u"New"_s}}), csr::Database::kOwnIdBase + 5);
}

// Measurements made with a known burn rate: the fit must find it again from another start value.
void CoreTest::powderFitFindsTheBurnRate()
{
    auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(lf);
    const double trueBa = 0.65;
    csr::SimInput truth = csr::SimInput::fromLoad(*lf);
    truth.vivacityBa = trueBa;
    csr::Measurement m{.title = u"M"_s, .charges = {}, .attributes = {}};
    for (const double g : {2.4, 2.6, 2.75})
    {
        truth.charge_g = g;
        const csr::SimResult r = csr::simulate(truth);
        QVERIFY(r.ok());
        csr::MeasuredCharge c = csr::MeasuredCharge::create(u"c"_s, g);
        for (const double d : {-3.0, -1.0, 0.0, 1.0, 3.0})
            c.shots.push_back({.velocity_ms = r.muzzleVelocity_ms + d});  // scatter, mean exact
        m.charges.push_back(c);
    }
    lf->appendixXml = csr::writeMeasurement(lf->appendixXml, m);
    lf->propellant.set(u"Ba", 0.58);  // the start value

    QStringList warnings;
    const auto samples = csr::powderfit::samples(*lf, u"8x57"_s, &warnings);
    QCOMPARE(samples.size(), std::size_t{3});
    QCOMPARE(samples[0].shots, 5);
    QCOMPARE(csr::powderfit::defaultParams(samples).size(), std::size_t{2});  // Ba, a0 for three charges
    const auto res = csr::powderfit::fit(samples, {.params = {csr::powderfit::Param::Ba}, .pressureWeight = 1.0, .maxIterations = 60});
    QVERIFY(res.improved);
    QCOMPARE_LT(std::abs(res.after[0] / trueBa - 1.0), 0.002);
    QCOMPARE_LT(res.velocityRmsAfter, 0.001);
    QCOMPARE_GT(res.velocityRmsBefore, 0.01);

    // the quality of the fit: a good fit of few charges is not top quality, a bad fit is low, none is unknown
    QCOMPARE(csr::powderfit::fitQuality(res), 0.05);  // ~0 % error, but 3 of 100 charges
    csr::powderfit::Result r;
    QCOMPARE(csr::powderfit::fitQuality(r), 0.0);
    r.samples.resize(200);
    r.velocityRmsAfter = 0.0;
    QCOMPARE(csr::powderfit::fitQuality(r), 1.0);
    r.velocityRmsAfter = 0.04;
    QCOMPARE(csr::powderfit::fitQuality(r), 0.75);  // 1 - 4 / 15 = 0.73
    r.velocityRmsAfter = 0.2;                       // beyond 15 %: the lowest grade, not "unknown"
    QCOMPARE(csr::powderfit::fitQuality(r), 0.05);
    r.velocityRmsAfter = 0.0;
    r.pressureRmsAfter = 0.1;  // mean of 1.0 and 0.67
    QCOMPARE(csr::powderfit::fitQuality(r), 0.85);

    // the fitted value goes into the load
    csr::powderfit::apply(lf->propellant, res);
    QCOMPARE_LT(std::abs(lf->propellant.number(u"Ba") - trueBa), 0.002);

    QString error;
    QCOMPARE(csr::powderfit::parse(u"Ba, z1"_s, &error).size(), std::size_t{2});
    QVERIFY(csr::powderfit::parse(u"Ba,colour"_s, &error).empty());
    QVERIFY(error.contains(u"colour"_s));
}

void CoreTest::languageResolution_data()
{
    QTest::addColumn<QStringList>("requested");
    QTest::addColumn<QStringList>("available");
    QTest::addColumn<QString>("expected");
    const QStringList none{u"en_US"_s};
    const QStringList de{u"en_US"_s, u"de_DE"_s, u"fr_FR"_s};
    QTest::newRow("no request -> default") << QStringList{} << de << u"en_US"_s;
    QTest::newRow("exact") << QStringList{u"fr_FR"_s} << de << u"fr_FR"_s;
    QTest::newRow("other country, same language") << QStringList{u"de_AT"_s} << de << u"de_DE"_s;
    QTest::newRow("bcp47 tag") << QStringList{u"de-CH"_s} << de << u"de_DE"_s;
    QTest::newRow("posix with encoding") << QStringList{u"fr_FR.UTF-8"_s} << de << u"fr_FR"_s;
    QTest::newRow("unknown language -> default") << QStringList{u"ja_JP"_s} << de << u"en_US"_s;
    QTest::newRow("english variants -> default") << QStringList{u"en-GB"_s} << de << u"en_US"_s;
    QTest::newRow("first usable wins") << QStringList{u"ja"_s, u"fr"_s, u"de"_s} << de << u"fr_FR"_s;
    QTest::newRow("english first stops the search") << QStringList{u"en_US"_s, u"de_DE"_s} << de << u"en_US"_s;
    QTest::newRow("nothing shipped") << QStringList{u"de_DE"_s} << none << u"en_US"_s;
    const QStringList nordic{u"en_US"_s, u"sv_SE"_s, u"nb_NO"_s, u"es_ES"_s};
    QTest::newRow("bokmal exact") << QStringList{u"nb_NO"_s} << nordic << u"nb_NO"_s;
    QTest::newRow("norwegian macro language -> bokmal") << QStringList{u"no_NO.UTF-8"_s} << nordic << u"nb_NO"_s;
    QTest::newRow("nynorsk -> bokmal") << QStringList{u"nn-NO"_s} << nordic << u"nb_NO"_s;
    QTest::newRow("swedish in finland") << QStringList{u"sv_FI"_s} << nordic << u"sv_SE"_s;
    QTest::newRow("spanish in mexico") << QStringList{u"es-MX"_s} << nordic << u"es_ES"_s;
}

void CoreTest::languageResolution()
{
    QFETCH(QStringList, requested);
    QFETCH(QStringList, available);
    QFETCH(QString, expected);
    QCOMPARE(csr::resolveLanguage(requested, available), expected);
}

void CoreTest::normalizeLanguageTags()
{
    QCOMPARE(csr::normalizeLanguage(u"de-at"_s), u"de_AT"_s);
    QCOMPARE(csr::normalizeLanguage(u"DE_de.UTF-8"_s), u"de_DE"_s);
    QCOMPARE(csr::normalizeLanguage(u"sr_RS@latin"_s), u"sr_RS"_s);
    QCOMPARE(csr::normalizeLanguage(u"fr"_s), u"fr"_s);
    QCOMPARE(csr::normalizeLanguage({}), QString());
}

namespace
{

// First non-deleted record of `table` matching the SQL condition.
std::optional<QVariantMap> findRecord(csr::Database &db, csr::Table t, const QString &where)
{
    QSqlQuery q(db.handle());
    if (!q.exec(u"SELECT id FROM %1 WHERE geloescht = 0 AND %2 ORDER BY id"_s.arg(QLatin1String(csr::tableName(t)), where)) || !q.next())
        return std::nullopt;
    return db.record(t, q.value(0).toInt());
}

}  // namespace

void CoreTest::loadBuilderMatchesOriginal()
{
    const QString dbPath = QStringLiteral(CSR_SOURCE_DIR "/tools/GordonsReloadingTool.plain.db");
    if (!QFile::exists(dbPath)) QSKIP("plain database not available");
    csr::Database db;
    QVERIFY(db.open(dbPath));
    const auto cal = findRecord(db, csr::Table::Caliber, u"cipname = '8 x 57 IS'"_s);
    const auto prj = findRecord(db, csr::Table::Projectile, u"mname = 'Sellier-Bellot' AND pname = 'FMJ-BT 2910' AND caliber = '.323'"_s);
    const auto pro = findRecord(db, csr::Table::Propellant, u"mname = 'Vihtavuori' AND pname = 'N150' AND lotid = '2021-11-13'"_s);
    QVERIFY(cal && prj && pro);

    // the same choices as in the sample load of the original program
    const csr::LoadFile built = csr::buildLoad(
        *cal, *prj, *pro,
        {.charge_g = 2.721554219989671, .barrelLength_mm = 600.0, .seatingDepth_mm = 10.4, .twistLength_mm = 240.0, .gunWeight_kg = 3.7},
        db.columns(csr::Table::Caliber));
    const auto orig = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(orig);

    // (the sample's bullet is spelled "FMJ-BT #2910", the database has "FMJ-BT 2910")
    QCOMPARE(QString(built.title).remove(u'#'), QString(orig->title).remove(u'#'));
    QCOMPARE(built.caliber.text(u"CaliberName"), orig->caliber.text(u"CaliberName"));
    for (const char16_t *k : {u"oal", u"caselen", u"Dz", u"Aeff", u"pMaxZul", u"ps"})
        QCOMPARE(built.caliber.number(k), orig->caliber.number(k));
    QCOMPARE(built.caliber.number(u"sebert"), csr::kDefaultSebert);  // new loads start with the physical model's factor, not the record's
    QCOMPARE(built.caliber.text(u"method"), orig->caliber.text(u"method"));
    // the original's case volume was entered by hand (4.1100 cm3); the database says 4.1017 cm3
    QVERIFY(std::abs(built.caliber.number(u"casevol") / orig->caliber.number(u"casevol") - 1.0) < 0.003);
    for (const char16_t *k : {u"xe", u"twistlen", u"mgun"}) QCOMPARE(built.gun.number(k), orig->gun.number(k));
    for (const char16_t *k : {u"Dbul", u"mp", u"gdepth", u"glen", u"gpressure", u"gtailh", u"gTailDiaA", u"gTailDiaB", u"gTailType"})
        QCOMPARE(built.projectile.number(k), orig->projectile.number(k));
    QCOMPARE(QString(built.projectile.text(u"ProjectileName")).remove(u'#'),
             QString(orig->projectile.text(u"ProjectileName")).remove(u'#'));
    for (const char16_t *k : {u"Ba", u"Qex", u"k", u"a0", u"z1", u"z2", u"pc", u"pcd", u"mc", u"laddermc"})
        QCOMPARE(built.propellant.number(k), orig->propellant.number(k));

    // same set and order of fields as the original program writes (the primer, the additional start pressure and the bullet material
    // are this program's, left out of the export)
    QCOMPARE(built.caliber.text(u"primer"), u"LR"_s);
    for (const auto sel : {&csr::LoadFile::caliber, &csr::LoadFile::gun, &csr::LoadFile::projectile, &csr::LoadFile::propellant})
    {
        std::vector<csr::Entry> a = (built.*sel).entries();
        std::erase_if(a,
                      [](const csr::Entry &e) {
                          return e.name == u"primer" || e.name == u"psadd" || e.name == u"psref" || e.name == u"primerref" ||
                                 e.name == u"gmaterial";
                      });
        const auto &b = ((*orig).*sel).entries();
        QCOMPARE(a.size(), b.size());
        for (std::size_t i = 0; i < a.size(); ++i)
        {
            QCOMPARE(a[i].name, b[i].name);
            QCOMPARE(a[i].unit, b[i].unit);
            QCOMPARE(a[i].type, b[i].type);
        }
    }
    QCOMPARE(built.caliberFile.entries().size(), orig->caliberFile.entries().size());
    QCOMPARE(built.caliberFile.text(u"cipname"), orig->caliberFile.text(u"cipname"));

    // and it survives a write/read cycle and simulates
    const auto again = csr::LoadFile::parse(built.toXml());
    QVERIFY(again);
    QCOMPARE(again->caliber.text(u"CaliberName"), built.caliber.text(u"CaliberName"));
    const csr::SimResult r = csr::simulate(csr::SimInput::fromLoad(built));
    QVERIFY(r.ok());
    QVERIFY(r.muzzleVelocity_ms > 600.0 && r.muzzleVelocity_ms < 760.0);
}

void CoreTest::loadBuilderDefaultsAreSane()
{
    const QString dbPath = QStringLiteral(CSR_SOURCE_DIR "/tools/GordonsReloadingTool.plain.db");
    if (!QFile::exists(dbPath)) QSKIP("plain database not available");
    csr::Database db;
    QVERIFY(db.open(dbPath));
    const auto cal = findRecord(db, csr::Table::Caliber, u"cipname = '.45 Auto'"_s);
    const auto prj = findRecord(db, csr::Table::Projectile, u"caliber = '.451'"_s);
    const auto pro = findRecord(db, csr::Table::Propellant, u"mname = 'Vihtavuori' AND pname = 'N340'"_s);
    QVERIFY(cal && prj && pro);
    QCOMPARE(csr::defaultBarrelLength_mm(*cal), 150.0);  // pistol cartridge
    const csr::LoadFile lf = csr::buildLoad(*cal, *prj, *pro);
    const csr::SimInput in = csr::SimInput::fromLoad(lf);
    QVERIFY(in.charge_g > 0.1 && in.charge_g < 3.0);
    QVERIFY(in.seatingDepth_mm >= 2.0);
    QVERIFY(csr::simulate(in).ok());
}

void CoreTest::unitConversions_data()
{
    using csr::units::Quantity;
    QTest::addColumn<int>("quantity");
    QTest::addColumn<QString>("unit");
    QTest::addColumn<double>("base");
    QTest::addColumn<double>("shown");
    const auto row = [](const char *name, Quantity q, const char *unit, double base, double shown)
    { QTest::newRow(name) << static_cast<int>(q) << QString::fromLatin1(unit) << base << shown; };
    row("25.4 mm = 1 in", Quantity::Length, "in", 25.4, 1.0);
    row("8.2 mm in cm", Quantity::Length, "cm", 8.2, 0.82);
    row("1 grain", Quantity::BulletMass, "grain", 0.06479890999975, 1.0);
    row("196 grain", Quantity::BulletMass, "grain", 12.700586359951, 196.0);
    row("1 bar in psi", Quantity::Pressure, "psi", 1.0, 14.503773773);
    row("3900 bar in MPa", Quantity::Pressure, "mpa", 3900.0, 390.0);
    row("m/s to ft/s", Quantity::Velocity, "fps", 100.0, 328.0839895);
    row("case volume in grain H2O", Quantity::Volume, "grh2o", 63.3 * 0.06479890999975, 63.3);
    row("21 C in F", Quantity::Temperature, "fahr", 21.0, 69.8);
    row("-20 C in F", Quantity::Temperature, "fahr", -20.0, -4.0);
    row("100 C in F", Quantity::Temperature, "fahr", 100.0, 212.0);
    row("J to ft-lbf", Quantity::Energy, "ftlbf", 1.3558179483314, 1.0);
    row("kg to lb", Quantity::GunMass, "lb", 0.45359237, 1.0);
    row("N to lbf", Quantity::Force, "lbf", 4.4482216152605, 1.0);
}

void CoreTest::unitConversions()
{
    QFETCH(int, quantity);
    QFETCH(QString, unit);
    QFETCH(double, base);
    QFETCH(double, shown);
    const auto *u = csr::units::findUnit(static_cast<csr::units::Quantity>(quantity), unit);
    QVERIFY(u);
    QVERIFY(std::abs(csr::units::toDisplay(base, *u) - shown) < 1e-6 * std::max(1.0, std::abs(shown)) * 10);
    QVERIFY(std::abs(csr::units::fromDisplay(shown, *u) - base) < 1e-6 * std::max(1.0, std::abs(base)) * 10);
    // round trip is exact enough for editing
    QVERIFY(std::abs(csr::units::fromDisplay(csr::units::toDisplay(base, *u), *u) - base) < 1e-9 * std::max(1.0, std::abs(base)));
}

void CoreTest::unitSystemsAndParsing()
{
    using csr::units::Quantity;
    using csr::units::System;
    QCOMPARE(csr::units::quantityOfFileUnit(u"mm"_s), Quantity::Length);
    QCOMPARE(csr::units::quantityOfFileUnit(u"Cel"_s), Quantity::Temperature);
    QCOMPARE(csr::units::quantityOfFileUnit(u"kJ/kg"_s), Quantity::None);  // no alternatives
    QCOMPARE(csr::units::quantityOfFileUnit(u""_s), Quantity::None);
    QCOMPARE(QString::fromLatin1(csr::units::systemUnit(Quantity::Length, System::Metric).id), u"mm"_s);
    QCOMPARE(QString::fromLatin1(csr::units::systemUnit(Quantity::Length, System::Imperial).id), u"in"_s);
    QCOMPARE(QString::fromLatin1(csr::units::systemUnit(Quantity::BulletMass, System::Original).id), u"grain"_s);
    QCOMPARE(QString::fromLatin1(csr::units::systemUnit(Quantity::Pressure, System::Original).id), u"bar"_s);
    QCOMPARE(QString::fromLatin1(csr::units::systemUnit(Quantity::Volume, System::Imperial).id), u"grh2o"_s);
    QVERIFY(csr::units::unitsOf(Quantity::None).empty());

    // typing "196" while the unit is grain stores the metric value; both decimal separators are accepted
    const auto *grain = csr::units::findUnit(Quantity::BulletMass, u"grain"_s);
    QVERIFY(grain);
    QVERIFY(std::abs(*csr::units::parseToBase(u"196"_s, *grain) - 12.700586359951) < 1e-9);
    QVERIFY(std::abs(*csr::units::parseToBase(u"0.5"_s, *grain) - 0.5 * 0.06479890999975) < 1e-12);
    QVERIFY(!csr::units::parseToBase(u"abc"_s, *grain));
    QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
    QCOMPARE(csr::units::format(8.2, *csr::units::findUnit(Quantity::Length, u"mm"_s)), u"8.20"_s);
    QCOMPARE(csr::units::format(25.4, *csr::units::findUnit(Quantity::Length, u"in"_s)), u"1.000"_s);
}

namespace
{

// The 24 bytes of a PNG that the report engine reads: signature, IHDR chunk length and tag, width, height.
QByteArray fakePng(int w, int h)
{
    QByteArray b("\x89PNG\r\n\x1a\n\0\0\0\x0dIHDR", 16);
    for (int v : {w, h})
    {
        b.append(static_cast<char>((v >> 24) & 0xff));
        b.append(static_cast<char>((v >> 16) & 0xff));
        b.append(static_cast<char>((v >> 8) & 0xff));
        b.append(static_cast<char>(v & 0xff));
    }
    return b;
}

struct Records
{
    csr::Database db;
    std::optional<QVariantMap> cal, prj, pro;
    csr::LoadFile load;
};

// An 8x57 IS load with a Sellier-Bellot bullet and N150, charge 2.72 g, built from the database.
bool makeBaseLoad(Records &r)
{
    const QString dbPath = QStringLiteral(CSR_SOURCE_DIR "/tools/GordonsReloadingTool.plain.db");
    if (!QFile::exists(dbPath) || !r.db.open(dbPath)) return false;
    r.cal = findRecord(r.db, csr::Table::Caliber, u"cipname = '8 x 57 IS'"_s);
    r.prj = findRecord(r.db, csr::Table::Projectile, u"mname = 'Sellier-Bellot' AND pname = 'FMJ-BT 2910'"_s);
    r.pro = findRecord(r.db, csr::Table::Propellant, u"mname = 'Vihtavuori' AND pname = 'N150' AND lotid = '2021-11-13'"_s);
    if (!r.cal || !r.prj || !r.pro) return false;
    r.load = csr::buildLoad(*r.cal, *r.prj, *r.pro,
                            {.charge_g = 2.5,
                             .barrelLength_mm = 650.0,
                             .seatingDepth_mm = 9.0,
                             .twistLength_mm = 240.0,
                             .gunWeight_kg = 3.7,
                             .powderTemperature_C = 15.0},
                            r.db.columns(csr::Table::Caliber));
    return true;
}

}  // namespace

void CoreTest::replacingThePowderKeepsTheRest()
{
    Records r;
    if (!makeBaseLoad(r)) QSKIP("plain database not available");
    const auto n340 = findRecord(r.db, csr::Table::Propellant, u"mname = 'Vihtavuori' AND pname = 'N340'"_s);
    QVERIFY(n340);
    csr::LoadFile lf = r.load;
    csr::applyPropellant(lf, *n340);
    QCOMPARE(lf.propellant.text(u"pname"), u"N340"_s);
    QCOMPARE(lf.propellant.number(u"Ba"), n340->value(u"Ba"_s).toDouble());
    QVERIFY(lf.propellant.number(u"Ba") != r.load.propellant.number(u"Ba"));
    QCOMPARE(lf.propellant.number(u"mc"), 2.5);      // the charge is kept
    QCOMPARE(lf.propellant.number(u"pt"), 15.0);     // and the temperature
    QCOMPARE(lf.gun.number(u"xe"), 650.0);           // gun data untouched
    QCOMPARE(lf.projectile.number(u"gdepth"), 9.0);  // so is the bullet
    QCOMPARE(lf.projectile.text(u"pname"), r.load.projectile.text(u"pname"));
    QVERIFY(lf.title.contains(u"N340"_s) && !lf.title.contains(u"N150"_s));
    QCOMPARE(lf.propellant.entries().size(), r.load.propellant.entries().size());  // same fields, same order
    QVERIFY(csr::simulate(csr::SimInput::fromLoad(lf)).ok());

    // asking for the defaults of the new powder resets the charge
    csr::LoadFile lf2 = r.load;
    csr::applyPropellant(lf2, *n340, true, &*r.cal);
    QVERIFY(std::abs(lf2.propellant.number(u"mc") - csr::defaultCharge_g(*r.cal, *n340)) < 1e-12);
    QVERIFY(lf2.propellant.number(u"mc") != 2.5);
}

void CoreTest::replacingTheBulletUpdatesGeometry()
{
    Records r;
    if (!makeBaseLoad(r)) QSKIP("plain database not available");
    const auto other =
        findRecord(r.db, csr::Table::Projectile, u"caliber = '.323' AND gmass > 150 AND id <> %1"_s.arg(r.prj->value(u"id"_s).toInt()));
    QVERIFY(other);
    csr::LoadFile lf = r.load;
    csr::applyProjectile(lf, *other);
    QCOMPARE(lf.projectile.text(u"pname"), other->value(u"pname"_s).toString());
    QVERIFY(std::abs(lf.projectile.number(u"mp") - other->value(u"gmass"_s).toDouble() * csr::kGrainToGram) < 1e-9);
    QCOMPARE(lf.projectile.number(u"gdepth"), 9.0);  // seating depth kept
    QVERIFY(std::abs(lf.caliber.number(u"oal") - (57.0 + lf.projectile.number(u"glen") - 9.0)) < 1e-9);
    QCOMPARE(lf.caliber.number(u"ps"), lf.projectile.number(u"gpressure"));
    QVERIFY(lf.title.contains(other->value(u"pname"_s).toString()));
    QCOMPARE(lf.propellant.number(u"mc"), 2.5);

    csr::LoadFile lf2 = r.load;
    csr::applyProjectile(lf2, *other, true, &*r.cal);
    QVERIFY(std::abs(lf2.projectile.number(u"gdepth") - csr::defaultSeatingDepth_mm(*r.cal, *other)) < 1e-9);
}

void CoreTest::replacingTheCaliberCanResetDependentValues()
{
    Records r;
    if (!makeBaseLoad(r)) QSKIP("plain database not available");
    const auto auto45 = findRecord(r.db, csr::Table::Caliber, u"cipname = '.45 Auto'"_s);
    QVERIFY(auto45);
    csr::LoadFile kept = r.load;
    csr::applyCaliber(kept, *auto45, r.db.columns(csr::Table::Caliber));
    QCOMPARE(kept.caliber.text(u"CaliberName"), u".45 Auto (.45 ACP)"_s);
    QCOMPARE(kept.caliberFile.text(u"cipname"), u".45 Auto"_s);
    QCOMPARE(kept.caliber.number(u"caselen"), auto45->value(u"L3"_s).toDouble());
    QCOMPARE(kept.gun.number(u"xe"), 650.0);  // nothing else changes without the reset
    QCOMPARE(kept.propellant.number(u"mc"), 2.5);
    QCOMPARE(kept.projectile.number(u"gdepth"), 9.0);
    QVERIFY(kept.title.startsWith(u".45 Auto"_s));

    csr::LoadFile reset = r.load;
    csr::applyCaliber(reset, *auto45, r.db.columns(csr::Table::Caliber), true, &*r.prj, &*r.pro);
    QCOMPARE(reset.gun.number(u"xe"), 150.0);  // pistol barrel
    QVERIFY(std::abs(reset.projectile.number(u"gdepth") - csr::defaultSeatingDepth_mm(*auto45, *r.prj)) < 1e-9);
    QVERIFY(std::abs(reset.propellant.number(u"mc") - csr::defaultCharge_g(*auto45, *r.pro)) < 1e-12);
    QCOMPARE(reset.caliberFile.entries().size(), r.load.caliberFile.entries().size());
}

void CoreTest::reportNumberFormats_data()
{
    QTest::addColumn<double>("value");
    QTest::addColumn<QString>("format");
    QTest::addColumn<QString>("expected");
    const auto row = [](const char *name, double v, const char *f, const char *e)
    { QTest::newRow(name) << v << QString::fromUtf8(f) << QString::fromUtf8(e); };
    // the examples of the original's manual
    row("manual: #.000", 51.78, "#.000", "51.780");
    row("manual: with unit text", 51.78, "#.000 mm²", "51.780 mm²");
    // rounding and placeholders
    row("round half away", 2.5, "0", "3");
    row("round half away neg", -2.5, "0", "-3");
    row("0.005 -> 0.01", 0.005, "0.00", "0.01");
    row("# drops trailing zeros", 1.5, "#.##", "1.5");
    row("# drops all decimals", 2.0, "#.##", "2");
    row("0 keeps zeros", 2.0, "0.00", "2.00");
    row("mixed 0 and #", 2.5, "0.0#", "2.5");
    row("mixed 0 and # long", 2.125, "0.0#", "2.13");
    row("leading zeros", 3.14, "00.0", "03.1");
    row("# shows no integer zero", 0.5, "#.00", ".50");
    row("0 shows integer zero", 0.5, "0.00", "0.50");
    row("zero", 0.0, "0.00", "0.00");
    row("no negative zero", -0.001, "0.00", "0.00");
    // thousands, percent, parentheses, signs
    row("thousands", 1234567.891, "#,##0.00", "1,234,567.89");
    row("thousands small", 12.0, "#,##0", "12");
    row("percent", 0.7104, "0.0%", "71.0%");
    row("percent suffix text", 0.5, "0 %", "50 %");
    row("parentheses", 2.0, "(0.0)", "(2.0)");
    row("plus positive", 3.0, "+0.0", "+3.0");
    row("plus negative", -3.0, "+0.0", "-3.0");
    row("minus negative only", -3.0, "-0.0", "-3.0");
    row("minus positive", 3.0, "-0.0", "3.0");
    row("negative default", -3.25, "0.00", "-3.25");
    row("negative with parentheses", -2.0, "(0.0)", "(-2.0)");
    // scientific notation
    row("scientific", 12345.0, "0.00E+00", "1.23E+04");
    row("scientific small", 0.00123, "0.00E+00", "1.23E-03");
    row("scientific no plus", 12345.0, "0.0E00", "1.2E04");
    row("scientific carry", 9.999, "0.00E+00", "1.00E+01");
    row("scientific zero", 0.0, "0.0E+00", "0.0E+00");
    row("scientific negative", -1500.0, "0.0E+00", "-1.5E+03");
    // text without a pattern keeps the text
    row("only unit text", 4.0, " bar", " bar4");
    row("empty format", 1.25, "", "1.25");
}

void CoreTest::reportNumberFormats()
{
    QFETCH(double, value);
    QFETCH(QString, format);
    QFETCH(QString, expected);
    QLocale::setDefault(QLocale(QLocale::German, QLocale::Germany));  // output must not depend on the locale
    QCOMPARE(csr::report::formatNumber(value, format), expected);
    QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
}

void CoreTest::wikiBasicFormatting()
{
    using csr::report::wikiToHtml;
    QVERIFY(wikiToHtml(u"====== A ======"_s).contains(u"<h1>A</h1>"_s));
    QVERIFY(wikiToHtml(u"===== B ====="_s).contains(u"<h2>B</h2>"_s));
    QVERIFY(wikiToHtml(u"==== C ===="_s).contains(u"<h3>C</h3>"_s));
    QVERIFY(wikiToHtml(u"== E =="_s).contains(u"<h5>E</h5>"_s));
    const QString f = wikiToHtml(u"**a** //b// __c__ ''d''"_s);
    QVERIFY(f.contains(u"<b>a</b>"_s) && f.contains(u"<i>b</i>"_s) && f.contains(u"<u>c</u>"_s) && f.contains(u"<tt>d</tt>"_s));
    const QString combined = wikiToHtml(u"**__//x//__**"_s);
    QVERIFY(combined.contains(u"<b>"_s) && combined.contains(u"<u>"_s) && combined.contains(u"<i>x</i>"_s));
    // paragraphs from blank lines, a forced break only with two backslashes
    QCOMPARE(wikiToHtml(u"one\n\ntwo"_s).count(u"<p>"_s), 2);
    QVERIFY(wikiToHtml(u"line1\\\\ line2"_s).contains(u"<br>"_s));
    QVERIFY(!wikiToHtml(u"line1\nline2"_s).contains(u"<br>"_s));
    // typography
    const QString t = wikiToHtml(u"a -> b => c (c) (tm) -- d"_s);
    QVERIFY(t.contains(u"→"_s) && t.contains(u"⇒"_s) && t.contains(u"©"_s) && t.contains(u"™"_s) && t.contains(u"–"_s));
    // an italic marker inside a URL is not italics
    QVERIFY(wikiToHtml(u"see http://example.org/x"_s).contains(u"http://example.org/x"_s));
}

void CoreTest::wikiBlocks()
{
    using csr::report::wikiToHtml;
    QVERIFY(wikiToHtml(u"text\n\n----\n\nmore"_s).contains(u"<hr>"_s));
    // nested list
    const QString list = wikiToHtml(u"  * a\n  * b\n    * c\n  * d"_s);
    QCOMPARE(list.count(u"<ul>"_s), 2);
    QCOMPARE(list.count(u"</ul>"_s), 2);
    QCOMPARE(list.count(u"<li>"_s), 4);
    // a code block is literal: no list, no formatting
    const QString code = wikiToHtml(u"<code>\n  * not a list\n**not bold**\n</code>"_s);
    QVERIFY(code.contains(u"<pre>"_s) && code.contains(u"* not a list"_s) && code.contains(u"**not bold**"_s));
    QVERIFY(!code.contains(u"<ul>"_s) && !code.contains(u"<b>"_s));
    // an inline code tag on one line
    QVERIFY(wikiToHtml(u"<code>x = 1</code>"_s).contains(u"<pre>x = 1</pre>"_s));
}

void CoreTest::wikiTables()
{
    using csr::report::wikiToHtml;
    const QString t = wikiToHtml(u"^ H1 ^ H2 ^\n| a | b |\n| c | d |"_s);
    QCOMPARE(t.count(u"<table"_s), 1);
    QVERIFY(t.contains(u"<th>H1</th>"_s) && t.contains(u"<th>H2</th>"_s));
    QVERIFY(t.contains(u"<td>a</td>"_s) && t.contains(u"<td>d</td>"_s));
    QCOMPARE(t.count(u"<tr>"_s), 3);
    // an empty cell extends the one before it (column span)
    const QString span = wikiToHtml(u"| x | y ||\n| 1 | 2 | 3 |"_s);
    QVERIFY(span.contains(u"colspan=\"2\""_s));
    // the separator before a cell decides header or normal cell (vertical titles)
    const QString vert = wikiToHtml(u"|   ^ Head ^\n^ Side | cell |"_s);
    QVERIFY(vert.contains(u"<th>Head</th>"_s) && vert.contains(u"<th>Side</th>"_s) && vert.contains(u"<td>cell</td>"_s));
    // formatting works inside cells, and two tables are two tables
    QVERIFY(wikiToHtml(u"| **bold** |"_s).contains(u"<td><b>bold</b></td>"_s));
    QCOMPARE(wikiToHtml(u"| a |\n\ntext\n\n| b |"_s).count(u"<table"_s), 2);
}

void CoreTest::wikiImagesLinksAndTags()
{
    using csr::report::wikiToHtml;
    // known.png is 400 x 200 pixels
    const auto resolver = [](const QString &name) -> csr::report::ImageSource
    { return name == u"known.png"_s ? csr::report::ImageSource(u"data:image/png;base64,AAA"_s, 400, 200) : csr::report::ImageSource(); };
    // no size given: natural size
    QVERIFY(
        wikiToHtml(u"{{known.png}}"_s, resolver, 1000).contains(u"<img src=\"data:image/png;base64,AAA\" width=\"400\" height=\"200\">"_s));
    // a width in pixels keeps the aspect ratio
    const QString w80 = wikiToHtml(u"{{known.png?80}}"_s, resolver, 1000);
    QVERIFY(w80.contains(u"width=\"80\""_s) && w80.contains(u"height=\"40\""_s));
    // a percentage is turned into pixels of the page width (Qt rich text has no percentages)
    const QString pct = wikiToHtml(u"{{known.png?15%}}"_s, resolver, 1000);
    QVERIFY(pct.contains(u"width=\"150\""_s) && pct.contains(u"height=\"75\""_s));
    QVERIFY(!pct.contains(u"%\""_s));
    const QString full = wikiToHtml(u"{{known.png?100%}}"_s, resolver, 600);
    QVERIFY(full.contains(u"width=\"600\""_s) && full.contains(u"height=\"300\""_s));
    // explicit width and height
    const QString wh = wikiToHtml(u"{{known.png?100x50}}"_s, resolver, 1000);
    QVERIFY(wh.contains(u"width=\"100\""_s) && wh.contains(u"height=\"50\""_s));
    // an image is never wider than the page
    const QString wide = wikiToHtml(u"{{known.png}}"_s, resolver, 300);
    QVERIFY(wide.contains(u"width=\"300\""_s) && wide.contains(u"height=\"150\""_s));
    QVERIFY(wikiToHtml(u"{{known.png?900}}"_s, resolver, 300).contains(u"width=\"300\""_s));
    QVERIFY(wikiToHtml(u"{{known.png?100  }}"_s, resolver, 1000).contains(u"align=\"left\""_s));
    QVERIFY(wikiToHtml(u"{{  known.png?100}}"_s, resolver, 1000).contains(u"align=\"right\""_s));
    QVERIFY(wikiToHtml(u"{{known.png?100&link=https://example.org}}"_s, resolver).contains(u"<a href=\"https://example.org\">"_s));
    // an image of unknown size still gets the requested width
    const auto unknownSize = [](const QString &) { return csr::report::ImageSource(u"data:x"_s); };
    QVERIFY(wikiToHtml(u"{{a.png?50%}}"_s, unknownSize, 400).contains(u"width=\"200\""_s));
    // an image that cannot be resolved shows its name instead of a broken picture
    QVERIFY(wikiToHtml(u"{{missing.png}}"_s, resolver).contains(u"[missing.png]"_s));
    QVERIFY(!wikiToHtml(u"{{missing.png}}"_s, resolver).contains(u"<img"_s));
    QVERIFY(wikiToHtml(u"{{known.png}}"_s).contains(u"[known.png]"_s));  // no resolver at all

    QVERIFY(wikiToHtml(u"[[http://x.org|Site]]"_s).contains(u"<a href=\"http://x.org\">Site</a>"_s));
    QVERIFY(wikiToHtml(u"[[http://x.org]]"_s).contains(u">http://x.org</a>"_s));
    QVERIFY(wikiToHtml(u"[[me@example.org]]"_s).contains(u"mailto:me@example.org"_s));

    QVERIFY(wikiToHtml(u"<color red>x</color>"_s).contains(u"<span style=\"color:#e02020\">x</span>"_s));
    QVERIFY(wikiToHtml(u"<color #80ff80>x</color>"_s).contains(u"color:#80ff80"_s));
    QVERIFY(wikiToHtml(u"<color color_diagram_pressure>x</color>"_s).contains(u"color:#"_s));
    QVERIFY(wikiToHtml(u"<color nosuchcolor>x</color>"_s).contains(u"<span>x</span>"_s));  // unknown: plain
    QVERIFY(wikiToHtml(u"<size 150%>x</size>"_s).contains(u"font-size:15pt"_s));
    QVERIFY(wikiToHtml(u"<size=14>x</size>"_s).contains(u"font-size:14pt"_s));
}

void CoreTest::wikiEscapesHostileInput()
{
    using csr::report::wikiToHtml;
    const QString h = wikiToHtml(u"<script>alert(1)</script> & <img src=x onerror=y> **ok**"_s);
    QVERIFY(!h.contains(u"<script>"_s));
    QVERIFY(!h.contains(u"<img"_s));
    QVERIFY(h.contains(u"&lt;script&gt;"_s) && h.contains(u"&amp;"_s));
    QVERIFY(h.contains(u"<b>ok</b>"_s));
    // quotes in a link target cannot break out of the attribute
    const QString l = wikiToHtml(u"[[x\" onclick=\"y|t]]"_s);
    QVERIFY(!l.contains(u"onclick=\"y"_s));
    // an image name cannot inject either
    const auto resolver = [](const QString &) { return QString(); };
    QVERIFY(!wikiToHtml(u"{{a\"><script>.png}}"_s, resolver).contains(u"<script>"_s));
}

void CoreTest::wikiPageBreak()
{
    using csr::report::wikiToHtml;
    const QString h = wikiToHtml(u"before\n\n<pagebreak>\n\nafter"_s);
    QVERIFY(h.contains(u"page-break-before:always"_s));
    QVERIFY(h.indexOf(u"before"_s) < h.indexOf(u"page-break-before"_s) && h.indexOf(u"page-break-before"_s) < h.indexOf(u"after"_s));
    QVERIFY(!h.contains(u"&lt;pagebreak"_s));
    // inside a sentence it is just text
    QVERIFY(wikiToHtml(u"use <pagebreak> here"_s).contains(u"&lt;pagebreak&gt;"_s));
}

void CoreTest::reportPlaceholders()
{
    using namespace csr::report;
    Data d;
    d.set(u"work.Aeff"_s, Value::ofNumber(51.78, csr::units::Quantity::Area));
    d.set(u"work.CaliberName"_s, Value::ofText(u"8 x 57 IS"_s));
    d.set(u"result.LoadRatio"_s, Value::ofFraction(0.7104));
    d.set(u"work.k"_s, Value::ofNumber(1.2214));
    d.set(u"result.diagramm.png"_s, Value::ofImage(fakePng(800, 400)));
    // text, numbers with a format string (in the file's own unit), case-insensitive names
    QCOMPARE(expandPragmas(u"~~work.CaliberName~~"_s, d), u"8 x 57 IS"_s);
    QCOMPARE(expandPragmas(u"~~WORK.caliberNAME~~"_s, d), u"8 x 57 IS"_s);
    QCOMPARE(expandPragmas(u"~~work.Aeff(\"#.000\")~~"_s, d), u"51.780"_s);
    QCOMPARE(expandPragmas(u"~~work.Aeff(\"#.000 mm²\")~~"_s, d), u"51.780 mm²"_s);
    QCOMPARE(expandPragmas(u"~~ work.Aeff ( \"0.0\" ) ~~"_s, d), u"51.8"_s);  // spaces are tolerated
    // fractions are shown as percent, plain numbers with up to four decimals
    QCOMPARE(expandPragmas(u"~~result.LoadRatio~~"_s, d), u"71.0 %"_s);
    QCOMPARE(expandPragmas(u"~~result.LoadRatio(\"0.00\")~~"_s, d), u"0.71"_s);
    QCOMPARE(expandPragmas(u"~~work.k~~"_s, d), u"1.2214"_s);
    d.set(u"work.half"_s, Value::ofNumber(0.5));
    QCOMPARE(expandPragmas(u"~~work.half~~"_s, d), u"0.5"_s);  // automatic format keeps the leading zero
    // several in one text, surrounding text untouched
    QCOMPARE(expandPragmas(u"A=~~work.k(\"0.0\")~~ / B=~~work.k(\"0.00\")~~."_s, d), u"A=1.2 / B=1.22."_s);
    // images become wiki image syntax, the format string is their size
    QCOMPARE(expandPragmas(u"~~result.diagramm.png~~"_s, d), u"{{result.diagramm.png}}"_s);
    QCOMPARE(expandPragmas(u"~~result.diagramm.png(\"?40%\")~~"_s, d), u"{{result.diagramm.png?40%}}"_s);
    // an unknown value is visible in red, not silently empty
    QCOMPARE(expandPragmas(u"~~work.nothing~~"_s, d), u"<color red>[work.nothing?]</color>"_s);
    // text that only looks similar stays
    QCOMPARE(expandPragmas(u"a ~ b ~~ c"_s, d), u"a ~ b ~~ c"_s);
    // the rendered report embeds the image and shows the missing value in red
    const QString html = renderReport(u"~~work.CaliberName~~ {{result.diagramm.png}} ~~work.nothing~~"_s, d);
    QVERIFY(html.contains(u"8 x 57 IS"_s));
    QVERIFY(html.contains(u"data:image/png;base64,"_s));
    QVERIFY(html.contains(u"[work.nothing?]"_s) && html.contains(u"color:#e02020"_s));
}

void CoreTest::reportUnitsInPlaceholders()
{
    using namespace csr::report;
    using csr::units::Quantity;
    Data d;
    d.set(u"result.MaxPressure"_s, Value::ofNumber(2287.0, Quantity::Pressure));
    d.set(u"work.mp"_s, Value::ofNumber(12.7005863599, Quantity::BulletMass));
    d.set(u"work.pt"_s, Value::ofNumber(21.0, Quantity::Temperature));
    // default: the base unit
    QCOMPARE(expandPragmas(u"~~result.MaxPressure~~"_s, d), u"2287 bar"_s);
    // with the user's units: psi, grains, Fahrenheit (decimals of the unit, '.' as the decimal point)
    RenderOptions imperial;
    imperial.unitFor = [](Quantity q) -> const csr::units::Unit & { return csr::units::systemUnit(q, csr::units::System::Imperial); };
    QLocale::setDefault(QLocale(QLocale::German, QLocale::Germany));
    QCOMPARE(expandPragmas(u"~~result.MaxPressure~~"_s, d, imperial), u"33170 psi"_s);
    QCOMPARE(expandPragmas(u"~~work.mp~~"_s, d, imperial), u"196.00 grain"_s);
    QCOMPARE(expandPragmas(u"~~work.pt~~"_s, d, imperial), u"70 °F"_s);
    QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
    // an explicit format always means the file's base unit, so the template reads the same in every system
    QCOMPARE(expandPragmas(u"~~result.MaxPressure(\"0 bar\")~~"_s, d, imperial), u"2287 bar"_s);
    QCOMPARE(expandPragmas(u"~~work.mp(\"0.00 g\")~~"_s, d, imperial), u"12.70 g"_s);
}

void CoreTest::reportDataFromALoad()
{
    auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(lf);
    const csr::SimInput in = csr::SimInput::fromLoad(*lf);
    const csr::SimResult r = csr::simulate(in);
    QVERIFY(r.ok());
    const csr::report::Data d = csr::report::buildData(*lf, in, r, {QStringLiteral("/some/dir/my load.grtload")});
    const auto number = [&](const char *key)
    {
        const auto *v = d.find(QLatin1String(key));
        return v ? v->number : -1e99;
    };
    const auto text = [&](const char *key)
    {
        const auto *v = d.find(QLatin1String(key));
        return v ? v->text : QString();
    };

    QCOMPARE(text("file.caption"), u"my load"_s);
    QCOMPARE(text("file.name"), u"my load.grtload"_s);
    QCOMPARE(text("app.version"), u"9.9"_s);  // the report says which version made it
    QVERIFY(csr::report::defaultTemplate().contains(u"~~app.version~~"_s));
    QCOMPARE(text("work.CaliberName"), u"8 x 57 IS (8 x 57 JS)"_s);
    QCOMPARE(text("work.PropellantName"), u"Vihtavuori N150"_s);
    QCOMPARE(number("work.Dbul"), 8.2);
    QCOMPARE(number("work.xe"), 600.0);
    QCOMPARE(number("work.xeEff"), 600.0 - 46.6);  // the projectile path
    QCOMPARE(number("work.twistlen"), 240.0);
    QCOMPARE(number("work.gjump"), 0.0);
    QVERIFY(csr::report::defaultTemplate().contains(u"~~work.twistlen~~"_s) &&
            csr::report::defaultTemplate().contains(u"~~work.gjump~~"_s));
    QCOMPARE(text("work.gtailtype"), u"boattail"_s);
    QVERIFY(std::abs(number("work.gdepthc") - (10.4 - 5.1)) < 1e-9);  // guided seating depth: depth minus the boat tail
    QVERIFY(std::abs(number("work.Vb") - r.effectiveCaseVolume_cm3) < 1e-12);
    QVERIFY(std::abs(number("work.caliber") - 0.3228) < 0.001);  // inches
    // results come straight from the simulation
    QCOMPARE(number("result.MaxPressure"), r.maxPressure_bar);
    QCOMPARE(number("result.MuzzleVelocity"), r.muzzleVelocity_ms);
    QCOMPARE(number("result.LoadRatio"), r.loadRatio);
    QVERIFY(d.find(u"result.LoadRatio"_s)->percent);
    QVERIFY(number("result.OutflowVelocity") > r.muzzleVelocity_ms);  // the gases leave faster than the bullet
    QVERIFY(number("result.RecoilEnergy") > 0.0);                     // the sample has a gun weight
    // work.mc is the charge of the curve that is shown
    QCOMPARE(number("work.mc"), in.charge_g);

    // an unsaved load has no file name, but a caption
    const auto unsaved = csr::report::buildData(*lf, in, r, {});
    QCOMPARE(unsaved.find(u"file.caption"_s)->text, lf->title);
    QVERIFY(unsaved.find(u"file.name"_s)->text.isEmpty());
    // a load that cannot be simulated still has its inputs, but no results
    lf->propellant.set(u"mc", 50.0);
    const csr::SimInput bad = csr::SimInput::fromLoad(*lf);
    const csr::SimResult none = csr::simulate(bad);
    QVERIFY(!none.ok());
    const auto noResults = csr::report::buildData(*lf, bad, none, {});
    QVERIFY(noResults.find(u"work.mc"_s));
    QVERIFY(!noResults.find(u"result.MaxPressure"_s));
}

void CoreTest::defaultReportRendersEverything()
{
    auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(lf);
    const csr::SimInput in = csr::SimInput::fromLoad(*lf);
    const csr::SimResult r = csr::simulate(in);
    csr::report::Data d = csr::report::buildData(*lf, in, r, {QStringLiteral("/x/sample.grtload")});
    d.set(u"result.diagramm.png"_s, csr::report::Value::ofImage(fakePng(800, 400)));
    d.set(u"caliber.drawing.png"_s, csr::report::Value::ofImage(fakePng(330, 760)));
    d.set(u"caliber.chamber.png"_s, csr::report::Value::ofImage(fakePng(330, 760)));
    d.set(u"result.diagramCurves.png"_s, csr::report::Value::ofImage(fakePng(1100, 560)));
    d.set(u"result.diagramPropellant.png"_s, csr::report::Value::ofImage(fakePng(1100, 300)));
    const QString html = csr::report::renderReport(csr::report::defaultTemplate(), d);
    QVERIFY(!html.contains(u"[work."_s) && !html.contains(u"[result."_s));  // no unresolved placeholder in red
    QVERIFY(!html.contains(u"~~"_s));
    QVERIFY(html.contains(u"<h1>sample</h1>"_s));
    QVERIFY(html.contains(u"8 x 57 IS"_s) && html.contains(u"N150"_s));
    QVERIFY(html.contains(u" bar"_s) && html.contains(u" m/s"_s));
    QCOMPARE(html.count(u"<img"_s), 4);  // chart, burn rate, cartridge and chamber drawing
    QVERIFY(html.count(u"<table"_s) >= 3);
    QVERIFY(html.contains(u"Use at your own risk"_s));
    QVERIFY(html.contains(u"page-break-before"_s));  // the diagrams start on a new page
}

// A new load gets the default Sebert factor 0.25 whatever the caliber record holds (the project's records have none); the physical
// model treats a 0 of older loads as 0.25, the Original model keeps it (the original program computes with 0).
void CoreTest::sebertDefault()
{
    const QString dbPath = QStringLiteral(CSR_SOURCE_DIR "/tools/GordonsReloadingTool.plain.db");
    if (!QFile::exists(dbPath)) QSKIP("plain database not available");
    csr::Database db;
    QVERIFY(db.open(dbPath));
    auto cal = findRecord(db, csr::Table::Caliber, u"cipname = '8 x 57 IS'"_s);
    const auto prj = findRecord(db, csr::Table::Projectile, u"mname = 'Sellier-Bellot' AND pname = 'FMJ-BT 2910' AND caliber = '.323'"_s);
    const auto pro = findRecord(db, csr::Table::Propellant, u"mname = 'Vihtavuori' AND pname = 'N150' AND lotid = '2021-11-13'"_s);
    QVERIFY(cal && prj && pro);
    cal->insert(u"sebert"_s, 0.0);
    QCOMPARE(csr::buildLoad(*cal, *prj, *pro, {.charge_g = 2.7}).caliber.number(u"sebert"), csr::kDefaultSebert);
    cal->insert(u"sebert"_s, 0.7);
    QCOMPARE(csr::buildLoad(*cal, *prj, *pro, {.charge_g = 2.7}).caliber.number(u"sebert"), csr::kDefaultSebert);
    cal->remove(u"sebert"_s);
    QCOMPARE(csr::buildLoad(*cal, *prj, *pro, {.charge_g = 2.7}).caliber.number(u"sebert"), csr::kDefaultSebert);

    csr::SimInput zero = csr::SimInput::fromLoad(csr::buildLoad(*cal, *prj, *pro, {.charge_g = 2.7}));
    const csr::SimInput half = zero;  // the default factor
    zero.sebert = 0.0;
    const csr::Calibration physical = csr::calibrationFor(csr::CalibrationProfile::Physical);
    QCOMPARE(csr::simulate(zero, physical).maxPressure_bar, csr::simulate(half, physical).maxPressure_bar);
    const csr::Calibration original = csr::calibrationFor(csr::CalibrationProfile::Original);
    QVERIFY(csr::simulate(zero, original).maxPressure_bar != csr::simulate(half, original).maxPressure_bar);
    // the physical model has its own share of the charge and ignores the load's factor
    csr::SimInput heavy = half;
    heavy.sebert = 0.6;
    QCOMPARE(csr::simulate(heavy, physical).maxPressure_bar, csr::simulate(half, physical).maxPressure_bar);
}

// An own database of an older version (caliber table without the SAAMI pressure) gets the column when it is opened; the project's
// records carry it next to the C.I.P. Pmax.
void CoreTest::saamiColumnMigration()
{
    QTemporaryDir dir;
    const QString own = dir.filePath(u"old.db"_s);
    {
        QSqlDatabase old = QSqlDatabase::addDatabase(u"QSQLITE"_s, u"old"_s);
        old.setDatabaseName(own);
        QVERIFY(old.open());
        QSqlQuery q(old);
        QVERIFY(q.exec(u"CREATE TABLE caliber (id INTEGER PRIMARY KEY AUTOINCREMENT, cipname TEXT NOT NULL, Pmax FLOAT NOT NULL, "
                       "PK FLOAT NOT NULL)"_s));
        QVERIFY(q.exec(u"INSERT INTO caliber (id, cipname, Pmax, PK) VALUES (10000001, 'Old', 3500, 4000)"_s));
        QVERIFY(q.exec(u"CREATE TABLE projectile (id INTEGER PRIMARY KEY AUTOINCREMENT, mname TEXT NOT NULL, pname TEXT NOT NULL, "
                       "gtailtype INTEGER NOT NULL, descr TEXT NOT NULL)"_s));
        QVERIFY(q.exec(u"INSERT INTO projectile (id, mname, pname, gtailtype, descr) VALUES (10000001, 'Old', 'B', 0, '')"_s));
        old.close();
    }
    QSqlDatabase::removeDatabase(u"old"_s);
    csr::Database db;
    QVERIFY(db.open({}, own));
    const QStringList cols = db.columns(csr::Table::Caliber);
    QCOMPARE(cols.indexOf(u"PmaxSAAMI"_s), cols.indexOf(u"Pmax"_s) + 1);  // shown next to the C.I.P. value, not at the end
    const auto rec = db.record(csr::Table::Caliber, 10000001);
    QVERIFY(rec);
    QCOMPARE(rec->value(u"PmaxSAAMI"_s).toDouble(), 0.0);  // no SAAMI value known
    // the bullet material: added to an older projectile table, shown next to the base type, empty (jacketed) for the old records
    const QStringList oldBulletCols = db.columns(csr::Table::Projectile);
    QCOMPARE(oldBulletCols.indexOf(u"gmaterial"_s), oldBulletCols.indexOf(u"gtailtype"_s) + 1);
    const auto bullet = db.record(csr::Table::Projectile, 10000001);
    QVERIFY(bullet);
    QCOMPARE(bullet->value(u"gmaterial"_s).toString(), QString());

    csr::Database fresh;
    QVERIFY(fresh.open({}, dir.filePath(u"new.db"_s)));
    const QStringList freshCols = fresh.columns(csr::Table::Caliber);
    QCOMPARE(freshCols.indexOf(u"PmaxSAAMI"_s), freshCols.indexOf(u"Pmax"_s) + 1);
    const QStringList bulletCols = fresh.columns(csr::Table::Projectile);
    QCOMPARE(bulletCols.indexOf(u"gValid"_s), bulletCols.indexOf(u"glen"_s) + 1);  // the length's "measured" flag
    QCOMPARE(bulletCols.indexOf(u"gmaterial"_s), bulletCols.indexOf(u"gtailtype"_s) + 1);
}

// A manufacturer's bullet file: the header fills in the maker and the source, bad bullets are reported and left out, and the written file reads back.
void CoreTest::bulletFile()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    csr::Database db;
    QVERIFY(db.open({}, dir.filePath(u"own.db"_s)));
    const auto schema = db.schema(csr::Table::Projectile);

    QFile f(QStringLiteral(CSR_FIXTURE_DIR "/example.csrbullets"));
    QVERIFY(f.open(QIODevice::ReadOnly));
    const csr::projectdata::BulletFile file = csr::projectdata::readBulletFile(f.readAll(), schema);
    QVERIFY2(file.errors.isEmpty(), qPrintable(file.errors.join(u'\n')));
    QCOMPARE(file.bullets.size(), std::size_t{2});
    QCOMPARE(file.manufacturer, u"Acme Bullets"_s);
    QCOMPARE(file.bullets[0].value(u"mname"_s).toString(), u"Acme Bullets"_s);  // from the header
    QVERIFY(file.bullets[0].value(u"origin"_s).toString().startsWith(u"https://www.acme-bullets.example"_s));
    QCOMPARE(file.bullets[0].value(u"gtailtype"_s).toInt(), 2);

    // the written file reads back the same; a bullet of the header's manufacturer has no mname of its own in the file
    const QByteArray text = csr::projectdata::toBulletFile(file, schema);
    QVERIFY(!text.contains("\"mname\""));
    const csr::projectdata::BulletFile again = csr::projectdata::readBulletFile(text, schema);
    QVERIFY(again.errors.isEmpty());
    QCOMPARE(again.bullets.size(), file.bullets.size());
    QCOMPARE(again.bullets[1].value(u"gmass"_s).toDouble(), 150.0);

    // problems: a bullet is left out, the others stay; a validated flag is dropped; a plain record is read as well
    const auto read = [&](const QByteArray &json) { return csr::projectdata::readBulletFile(json, schema); };
    const auto mixed = read(R"({"format": "ChamberSimReloaded bullets", "version": 1, "manufacturer": "Acme", "bullets": [
        {"pname": "Good", "gdia": 7.82, "glen": 30, "gmass": 150, "gValid": true},
        {"pname": "Bad", "gdia": "wide", "glen": 30, "gmass": 150},
        {"gdia": 7.82, "glen": 30, "gmass": 150},
        {"pname": "Odd", "gdia": 7.82, "glen": 30, "gmass": 150, "colour": "red"}]})");
    QCOMPARE(mixed.bullets.size(), std::size_t{1});
    QVERIFY(!mixed.bullets[0].contains(u"gValid"_s));
    QVERIFY(mixed.errors.size() >= 3);  // one or more problems for each of the three bad bullets
    QVERIFY2(mixed.errors.join(u'\n').contains(u"bullet 2 (Bad): \"gdia\" must be a number"_s), qPrintable(mixed.errors.join(u'\n')));
    QVERIFY(mixed.errors.join(u'\n').contains(u"unknown column \"colour\""_s));
    QCOMPARE(read(R"([{"mname": "Acme", "pname": "Plain", "gdia": 7.82, "glen": 30, "gmass": 150}])").bullets.size(), std::size_t{1});
    QVERIFY(!read(R"({"format": "ChamberSimReloaded bullets", "version": 2, "bullets": []})").errors.isEmpty());  // a newer version
    QVERIFY(!read(R"({"format": "something else"})").errors.isEmpty());
    QVERIFY(!read("not json").errors.isEmpty());
}

// Measurements fitted for both models: the original's Ba and the physical values (velocities simulated with the physical model);
// applied together, the physical values refer to the new Ba and still apply. A load without physical values gets them.
void CoreTest::powderFitPhysicalValues()
{
    REQUIRE_PLAIN_DB();
    auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(lf);
    csr::writePhysicalBurn(lf->propellant, csr::PhysicalBurn{.Ba = 1.3, .a0 = 0.5, .z1 = 0.3, .z2 = 0.7});
    csr::SimInput truth = csr::SimInput::fromLoad(*lf);
    QVERIFY(truth.physicalBurn);
    const csr::Calibration physical = csr::calibrationFor(csr::CalibrationProfile::Physical);
    csr::Measurement m{.title = u"M"_s, .charges = {}, .attributes = {}};
    for (const double g : {2.4, 2.6, 2.75})
    {
        truth.charge_g = g;
        const csr::SimResult r = csr::simulate(truth, physical);
        QVERIFY(r.ok());
        csr::MeasuredCharge c = csr::MeasuredCharge::create(u"c"_s, g);
        c.shots.push_back({.velocity_ms = r.muzzleVelocity_ms});
        m.charges.push_back(c);
    }
    lf->appendixXml = csr::writeMeasurement(lf->appendixXml, m);
    csr::writePhysicalBurn(lf->propellant, csr::PhysicalBurn{.Ba = 1.1, .a0 = 0.5, .z1 = 0.3, .z2 = 0.7});  // the start value
    const double Ba = lf->propellant.number(u"Ba");

    QStringList warnings;
    const auto samples = csr::powderfit::samples(*lf, u"8x57"_s, &warnings);
    csr::setCalibrationProfile(csr::CalibrationProfile::Original);  // each model is fitted with its own constants, whatever is active
    const auto results =
        csr::powderfit::fitAll(samples, {.params = {csr::powderfit::Param::Ba}, .pressureWeight = 1.0, .maxIterations = 60});
    QCOMPARE(results.size(), std::size_t{2});
    QCOMPARE(results[0].model, csr::powderfit::Model::Original);
    const auto &res = results[1];
    QCOMPARE(res.model, csr::powderfit::Model::Physical);
    QVERIFY(res.improved);
    QCOMPARE_LT(std::abs(res.after[0] / 1.3 - 1.0), 0.003);
    csr::powderfit::apply(lf->propellant, results);  // the original's Ba first, then the physical values referring to it
    const auto burn = csr::readPhysicalBurn(lf->propellant);
    QVERIFY(burn);  // still valid: physRef is the new Ba
    QCOMPARE_LT(std::abs(burn->Ba / 1.3 - 1.0), 0.003);
    QCOMPARE(burn->z2, 0.7);  // not fitted: kept
    if (results[0].improved) QVERIFY(lf->propellant.number(u"Ba") != Ba);

    // a load without physical values (own or GRT powder) gets them from the physical fit
    csr::writePhysicalBurn(lf->propellant, std::nullopt);
    const auto fresh = csr::powderfit::samples(*lf, u"8x57"_s, &warnings);
    const auto physOnly = csr::powderfit::fit(
        fresh,
        {.params = {csr::powderfit::Param::Ba}, .pressureWeight = 1.0, .maxIterations = 60, .model = csr::powderfit::Model::Physical});
    QVERIFY(physOnly.improved);
    csr::powderfit::apply(lf->propellant, physOnly);
    QVERIFY(csr::readPhysicalBurn(lf->propellant));
    QCOMPARE_LT(physOnly.velocityRmsAfter, 0.01);  // another form function (the load's a0, z1, z2): Ba alone gets close, not exact
}

// A fit changes four values of the physical model: the grain geometry stays, so the load gives what the fit found; when only the original's
// values improve, the physical ones still apply. A fitted z1 or z2 respects the other one, which is not fitted.
void CoreTest::powderFitKeepsTheGrainAndTheOrderOfZ()
{
    using csr::powderfit::Param;
    auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(lf);
    const csr::PhysicalBurn truth{.Ba = 1.3,
                                  .a0 = 0.5,
                                  .z1 = 0.3,
                                  .z2 = 0.7,
                                  .grain = csr::GrainShape::Cylinder,
                                  .grainLd = 2.0,
                                  .grainHole = 0.2,
                                  .grainAmplitude = 0.9};
    const csr::Calibration physical = csr::calibrationFor(csr::CalibrationProfile::Physical);
    const auto measured = [&](const csr::PhysicalBurn &burn)
    {
        csr::writePhysicalBurn(lf->propellant, burn);
        csr::SimInput in = csr::SimInput::fromLoad(*lf);
        std::vector<csr::powderfit::Sample> samples;
        for (const double g : {2.4, 2.6, 2.75})
        {
            in.charge_g = g;
            const csr::SimResult r = csr::simulate(in, physical);
            samples.push_back({.source = u"t"_s, .input = in, .charge_g = g, .shots = 3, .velocity_ms = r.muzzleVelocity_ms});
        }
        return samples;
    };
    auto samples = measured(truth);
    csr::PhysicalBurn start = truth;
    start.Ba = 1.1;
    csr::writePhysicalBurn(lf->propellant, start);
    for (auto &s : samples) s.input = csr::SimInput::fromLoad(*lf);
    auto results = csr::powderfit::fitAll(samples, {.params = {Param::Ba}});
    QVERIFY(results[0].improved && results[1].improved);
    const auto check = [&](const csr::powderfit::Result &fitted)
    {
        const auto burn = csr::readPhysicalBurn(lf->propellant);
        QVERIFY(burn);
        QCOMPARE(burn->grain, truth.grain);
        QCOMPARE(burn->grainLd, truth.grainLd);
        QCOMPARE(burn->grainHole, truth.grainHole);
        QCOMPARE(burn->grainAmplitude, truth.grainAmplitude);
        csr::SimInput in = csr::SimInput::fromLoad(*lf);
        in.charge_g = 2.6;
        QCOMPARE_LT(std::abs(csr::simulate(in, physical).muzzleVelocity_ms - fitted.samples[1].velocityAfter), 0.01);
    };
    csr::EntryList before = lf->propellant;
    csr::powderfit::apply(lf->propellant, results);
    check(results[1]);

    // the physical values fit already: only the original's change
    lf->propellant = before;
    samples = measured(truth);
    results = csr::powderfit::fitAll(samples, {.params = {Param::Ba}});
    QVERIFY(results[0].improved);
    results[1].improved = false;
    csr::powderfit::apply(lf->propellant, results);
    check(results[1]);

    // velocities far below what z1 alone can give push it upwards: it stays below the load's z2 (and the other way round)
    for (const Param p : {Param::Z1, Param::Z2})
        for (const double factor : {0.6, 1.6})
        {
            auto far = samples;
            for (auto &s : far) s.velocity_ms *= factor;
            for (const auto model : {csr::powderfit::Model::Original, csr::powderfit::Model::Physical})
            {
                const auto r = csr::powderfit::fit(far, {.params = {p}, .model = model});
                const auto &in = far.front().input;
                const bool phys = model == csr::powderfit::Model::Physical;
                const double z1 = p == Param::Z1 ? r.after[0] : phys ? in.physicalBurn->z1 : in.z1;
                const double z2 = p == Param::Z2 ? r.after[0] : phys ? in.physicalBurn->z2 : in.z2;
                QVERIFY2(z1 < z2, qPrintable(u"z1 %1, z2 %2"_s.arg(z1).arg(z2)));
            }
        }
}

// A powder without bulk density is invalid input, not a charge that is too high.
void CoreTest::missingBulkDensityIsInvalidInput()
{
    const auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(lf);
    csr::SimInput in = csr::SimInput::fromLoad(*lf);
    in.bulkDensity_kgm3 = 0.0;
    const csr::SimResult r = csr::simulate(in);
    QCOMPARE(r.status, csr::SimStatus::InvalidInput);
    QCOMPARE(r.invalidField, csr::InvalidField::Propellant);
}

// The angle i of the throat is shown as a number, not converted like the lengths of the C.I.P. drawing.
void CoreTest::throatAngleIsNoLength()
{
    using csr::units::Quantity;
    QCOMPARE(csr::dbfields::describe(csr::Table::Caliber, u"c_i_"_s, u"FLOAT"_s).quantity, Quantity::None);
    QCOMPARE(csr::dbfields::describe(csr::Table::Caliber, u"c_s_"_s, u"FLOAT"_s).quantity, Quantity::Length);
}

// The column "source" exists only in the database's views: it does not get into the load's copy of the caliber record.
void CoreTest::caliberRecordLeavesTheSourceOut()
{
    csr::LoadFile lf;
    QVERIFY(csr::attachCaliberRecord(lf, {{u"cipname"_s, u"8 x 57 IS"_s}, {u"source"_s, u"project"_s}}));
    QCOMPARE(lf.caliberFile.text(u"cipname"), u"8 x 57 IS"_s);
    QVERIFY(!lf.caliberFile.find(u"source"));
}

// The powder is not burnt out at the muzzle: the report has a dash for time and place, not the red mark of an unknown value.
void CoreTest::reportNamesALateBurnout()
{
    const auto lf = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/8x57is.grtload"));
    QVERIFY(lf);
    csr::SimInput in = csr::SimInput::fromLoad(*lf);
    in.barrelLength_mm = 150.0;
    const csr::SimResult r = csr::simulate(in);
    QVERIFY(r.ok() && !r.burnoutInBarrel);
    const auto data = csr::report::buildData(*lf, in, r, {});
    QVERIFY(data.find(u"result.BurnOutTime"_s));
    QVERIFY(data.find(u"result.BurnOutPos"_s));
}

// The primer of a load (primer.h, loadbuilder.h): the caliber's usual one; start pressure = 250 bar + additional, the physical model adds the
// primer's offset; a load without primer keeps its start pressure exactly; the export leaves primer and psadd out.
void CoreTest::primerGivesTheStartPressure()
{
    // the usual primer: the record's, else from the case
    QCOMPARE(csr::primerOfCaliber({{u"primer"_s, u"LPM"_s}, {u"P1"_s, 9.6}}), u"LPM"_s);
    QCOMPARE(csr::primerOfCaliber({{u"ciptype"_s, u"4 pistol/revolver"_s}, {u"P1"_s, 9.93}}), u"SP"_s);   // 9 mm Luger
    QCOMPARE(csr::primerOfCaliber({{u"ciptype"_s, u"4 pistol/revolver"_s}, {u"P1"_s, 12.09}}), u"LP"_s);  // 45 Auto
    QCOMPARE(csr::primerOfCaliber({{u"ciptype"_s, u"1 rimless"_s}, {u"P1"_s, 9.58}}), u"SR"_s);           // 223 Rem.
    QCOMPARE(csr::primerOfCaliber({{u"ciptype"_s, u"1 rimless"_s}, {u"P1"_s, 11.96}}), u"LR"_s);          // 308 Win.
    QCOMPARE(csr::primerOfCaliber({{u"ciptype"_s, u"3 belted"_s}, {u"P1"_s, 13.0}}), u"LRM"_s);           // 300 Win. Mag.
    QCOMPARE(csr::primerOfCaliber({{u"cipname"_s, u"12.7 x 99 (50 BMG)"_s}, {u"P1"_s, 20.4}}), u"BMG"_s);
    QCOMPARE(csr::primerOfCaliber({{u"ciptype"_s, u"5 rimfire"_s}}), QString());
    QCOMPARE(csr::primerOfCaliber({{u"primer"_s, u"XYZ"_s}, {u"ciptype"_s, u"1 rimless"_s}, {u"P1"_s, 9.58}}), u"SR"_s);  // unknown code

    // start pressures from a file: LR 300 bar, SR 200 bar and a dependence on the case volume
    QTemporaryDir dir;
    const QString file = dir.filePath(u"primers.json"_s);
    {
        QFile f(file);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(R"({"primers": {"LR": 300, "SR": 200}, "volumeExponent": 0, "referenceVolume_cm3": 3})");
    }
    csr::setPrimerFile(file);
    const auto restore = qScopeGuard([] { csr::setPrimerFile(QStringLiteral(":/data/physical/primers.json")); });
    QCOMPARE(csr::primerStartPressure_bar(u"LR"_s, 3.6), 300.0);
    QCOMPARE(csr::primerStartPressure_bar(u"SPM"_s, 3.6), csr::kReferenceStartPressure_bar);   // not in the file
    QCOMPARE(csr::primerStartPressure_bar(QString(), 3.6), csr::kReferenceStartPressure_bar);  // no primer

    // a new load: the caliber's primer, the bullet's start pressure above the 250 bar reference is the additional one
    const QVariantMap caliber{{u"cipname"_s, u"308 Win."_s},
                              {u"ciptype"_s, u"1 rimless"_s},
                              {u"P1"_s, 11.96},
                              {u"L3"_s, 51.18},
                              {u"V"_s, 56.0},
                              {u"c_Z"_s, 7.82},
                              {u"c_Q"_s, 47.5},
                              {u"Pmax"_s, 4150.0},
                              {u"G1"_s, 7.85}};
    const QVariantMap bullet{{u"mname"_s, u"Test"_s}, {u"pname"_s, u"FMJ"_s}, {u"gdia"_s, 7.82},
                             {u"glen"_s, 30.0},       {u"gmass"_s, 150.0},    {u"gpressure"_s, 330.0}};
    const QVariantMap powder{{u"mname"_s, u"Test"_s}, {u"pname"_s, u"P"_s}, {u"Ba"_s, 0.5},   {u"Qex"_s, 3800.0},
                             {u"k"_s, 1.24},          {u"pc"_s, 1600.0},    {u"pcd"_s, 900.0}};
    csr::LoadFile lf = csr::buildLoad(caliber, bullet, powder);
    QCOMPARE(lf.caliber.text(u"primer"), u"LR"_s);
    QCOMPARE(lf.caliber.number(u"psadd"), 80.0);
    QCOMPARE(lf.caliber.number(u"ps"), 330.0);  // the bullet's, as in the original
    QCOMPARE(lf.projectile.number(u"gpressure"), 330.0);
    QCOMPARE(csr::SimInput::fromLoad(lf).startPressure_bar, 330.0);
    QCOMPARE(csr::SimInput::fromLoad(lf).primerOffset_bar, 50.0);  // LR 300 - 250, physical model only
    lf.caliber.set(u"primer", u"SR"_s);                            // another primer: only the physical offset follows
    csr::updateStartPressure(lf);
    QCOMPARE(lf.caliber.number(u"ps"), 330.0);
    QCOMPARE(csr::SimInput::fromLoad(lf).primerOffset_bar, -50.0);
    lf.caliber.set(u"psadd", 900.0);  // not limited
    csr::updateStartPressure(lf);
    QCOMPARE(lf.caliber.number(u"psadd"), 900.0);
    QCOMPARE(lf.caliber.number(u"ps"), 1150.0);

    // the export leaves primer and psadd out (its ps has the sum); the own format keeps them
    const auto exported = csr::LoadFile::parse(lf.toXml(csr::FileFormat::Original));
    QVERIFY(exported);
    QVERIFY(!exported->caliber.find(u"primer") && !exported->caliber.find(u"psadd"));
    QCOMPARE(exported->caliber.number(u"ps"), 1150.0);
    const auto own = csr::LoadFile::parse(lf.toXml(csr::FileFormat::Reload));
    QVERIFY(own);
    QCOMPARE(own->caliber.text(u"primer"), u"SR"_s);
    QCOMPARE(own->caliber.number(u"psadd"), 900.0);

    // an older load (the export read back): the caliber's primer is added and the start pressure kept exactly, however far it is from
    // the reference (the original's records go from 20 to 950 bar)
    for (const double ps : {1150.0, 20.0, 950.0})
    {
        csr::LoadFile old = *exported;
        old.caliber.set(u"ps", ps);
        QVERIFY(csr::ensurePrimer(old));
        QCOMPARE(old.caliber.text(u"primer"), u"LR"_s);  // from the record copy in <caliberfile>
        QCOMPARE(old.caliber.number(u"psadd"), ps - 250.0);
        QCOMPARE(old.caliber.number(u"ps"), ps);
        QCOMPARE(csr::SimInput::fromLoad(old).startPressure_bar, ps);
        QVERIFY(!csr::ensurePrimer(old));  // only once
    }

    // the reference of the additional start pressure (psref): set with the load, kept in the own format only, added to a load of format 1 and to the export
    {
        csr::LoadFile fresh = csr::buildLoad(caliber, bullet, powder);
        QCOMPARE(fresh.caliber.number(u"psref"), 80.0);
        QCOMPARE(fresh.formatVersion, csr::kLoadFormatVersion);
        fresh.caliber.set(u"psadd", 120.0);  // a change of the user: the reference stays
        QCOMPARE(fresh.caliber.number(u"psref"), 80.0);
        const auto back = csr::LoadFile::parse(fresh.toXml(csr::FileFormat::Reload));
        QVERIFY(back);
        QCOMPARE(back->formatVersion, 2);
        QCOMPARE(back->caliber.number(u"psref"), 80.0);
        QVERIFY(!csr::LoadFile::parse(fresh.toXml(csr::FileFormat::Original))->caliber.find(u"psref"));
        QByteArray xml = fresh.toXml(csr::FileFormat::Reload);
        xml.replace("format=\"2\"", "format=\"1\"");
        auto v1 = csr::LoadFile::parse(xml);
        QVERIFY(v1);
        QCOMPARE(v1->formatVersion, 1);
        v1->caliber.entries().erase(std::ranges::find_if(v1->caliber.entries(), [](const csr::Entry &e) { return e.name == u"psref"; }));
        QVERIFY(!csr::ensurePrimer(*v1));               // it had primer and psadd already
        QCOMPARE(v1->caliber.number(u"psref"), 120.0);  // its additional start pressure is the reference: the results stay the same
        csr::LoadFile fromExport = *exported;
        QVERIFY(csr::ensurePrimer(fromExport));
        QCOMPARE(fromExport.caliber.number(u"psref"), fromExport.caliber.number(u"psadd"));
    }

    // the Original model gets the load's start pressure, the physical one adds the primer's offset
    {
        csr::LoadFile old = *exported;
        old.caliber.set(u"ps", 330.0);
        QVERIFY(csr::ensurePrimer(old));
        csr::SimInput in = csr::SimInput::fromLoad(old);
        const csr::Calibration original = csr::calibrationFor(csr::CalibrationProfile::Original);
        const csr::Calibration physical = csr::calibrationFor(csr::CalibrationProfile::Physical);
        csr::SimInput plain = in;
        plain.primerOffset_bar = 0.0;
        QCOMPARE(csr::simulate(in, original).maxPressure_bar, csr::simulate(plain, original).maxPressure_bar);
        csr::SimInput shifted = plain;
        shifted.startPressure_bar += in.primerOffset_bar;
        QCOMPARE(csr::simulate(in, physical).maxPressure_bar, csr::simulate(shifted, physical).maxPressure_bar);
        QVERIFY(csr::simulate(in, physical).maxPressure_bar != csr::simulate(plain, physical).maxPressure_bar);
    }

    // pistol and revolver cartridges: the floor of the start pressure (handgunStartFraction) does not swallow the changes of the load
    {
        auto pl = csr::LoadFile::read(QStringLiteral(CSR_FIXTURE_DIR "/357sig_no_caliberfile.grtload"));  // .357 SIG, ps 150 bar
        QVERIFY(pl);
        pl->caliberFile.entries().push_back({.name = u"ciptype"_s, .value = u"4 pistol/revolver"_s, .unit = {}, .type = {}, .descr = {}});
        QVERIFY(csr::ensurePrimer(*pl));
        QCOMPARE(pl->caliber.number(u"psref"), pl->caliber.number(u"psadd"));
        const csr::Calibration physical = csr::calibrationFor(csr::CalibrationProfile::Physical);
        csr::Calibration swallowed = physical;
        swallowed.handgunStartGain = 0.0;  // the floor alone
        QVERIFY(physical.handgunStartGain > 0.0);
        const csr::SimResult base = csr::simulate(csr::SimInput::fromLoad(*pl), physical);
        QVERIFY(base.ok());
        // a load as it was opened gives the result of the floor alone
        QCOMPARE(base.maxPressure_bar, csr::simulate(csr::SimInput::fromLoad(*pl), swallowed).maxPressure_bar);
        pl->caliber.set(u"psadd", pl->caliber.number(u"psref") + 60.0);  // +60 bar start pressure
        csr::updateStartPressure(*pl);
        const csr::SimInput changed = csr::SimInput::fromLoad(*pl);
        QVERIFY(csr::simulate(changed, physical).maxPressure_bar > base.maxPressure_bar);
        QCOMPARE(csr::simulate(changed, swallowed).maxPressure_bar, base.maxPressure_bar);  // what the floor alone did: nothing
        pl->caliber.set(u"psadd", pl->caliber.number(u"psref") - 60.0);
        csr::updateStartPressure(*pl);
        QVERIFY(csr::simulate(csr::SimInput::fromLoad(*pl), physical).maxPressure_bar < base.maxPressure_bar);
    }

    // the case volume dependence: start pressure * (V / 3 cm3)^-k
    {
        QFile f(file);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write(R"({"primers": {"LR": 300}, "volumeExponent": 0.5, "referenceVolume_cm3": 3})");
    }
    csr::setPrimerFile(file);
    QVERIFY(std::abs(csr::primerStartPressure_bar(u"LR"_s, 12.0) - 150.0) < 1e-9);
}

// The published loads show no effect of the small pistol primer types: a change to or from them keeps the start pressure of the cartridge's
// usual primer, in rifle and in handgun cartridges. The other types keep their own.
void CoreTest::smallPistolPrimerSwapChangesNothing()
{
    csr::setPrimerFile(QStringLiteral(CSR_SOURCE_DIR "/data/physical/primers.json"));  // the test has no built-in project data
    const auto restore = qScopeGuard([] { csr::setPrimerFile(QStringLiteral(":/data/physical/primers.json")); });
    QVERIFY(csr::primerStartPressure_bar(u"SP"_s, 1.0) != csr::primerStartPressure_bar(u"SPM"_s, 1.0));
    const QVariantMap bullet{{u"mname"_s, u"Test"_s}, {u"pname"_s, u"FMJ"_s}, {u"gdia"_s, 7.92}, {u"glen"_s, 14.0}, {u"gmass"_s, 100.0}};
    const QVariantMap powder{{u"mname"_s, u"Test"_s}, {u"pname"_s, u"P"_s}, {u"Ba"_s, 2.0},   {u"Qex"_s, 3800.0},
                             {u"k"_s, 1.24},          {u"pc"_s, 1600.0},    {u"pcd"_s, 700.0}};
    const auto caliber = [](const QString &type, const QString &primer, double pmax) -> QVariantMap
    {
        return {{u"cipname"_s, u"Test"_s}, {u"ciptype"_s, type}, {u"primer"_s, primer}, {u"P1"_s, 8.6}, {u"L3"_s, 30.0}, {u"V"_s, 19.0},
                {u"c_Z"_s, 7.92},          {u"c_Q"_s, 49.0},     {u"Pmax"_s, pmax},     {u"G1"_s, 7.95}};
    };
    const csr::Calibration physical = csr::calibrationFor(csr::CalibrationProfile::Physical);
    const auto pressure = [&](csr::LoadFile lf, const QString &primer)
    {
        lf.caliber.set(u"primer", primer);
        const csr::SimResult r = csr::simulate(csr::SimInput::fromLoad(lf), physical);
        return r.ok() ? r.maxPressure_bar : 0.0;
    };
    csr::LoadParams params;
    params.charge_g = 0.3;
    for (const auto &[type, usual, pmax] : {std::tuple{u"2 rimmed"_s, u"SPM"_s, 3100.0}, std::tuple{u"2 rimmed"_s, u"SP"_s, 3100.0},
                                            std::tuple{u"2 rimmed"_s, u"SR"_s, 3100.0},
                                            // a handgun cartridge whose floor (0.29 x 1000 bar) is below the type's start pressure
                                            std::tuple{u"4 pistol/revolver"_s, u"SP"_s, 1000.0}})
    {
        const csr::LoadFile lf = csr::buildLoad(caliber(type, usual, pmax), bullet, powder, params);
        QCOMPARE(lf.caliber.text(u"primerref"), usual);
        const double base = pressure(lf, usual);
        QVERIFY(base > 0.0);
        QCOMPARE(pressure(lf, u"SP"_s), base);
        QCOMPARE(pressure(lf, u"SPM"_s), base);
        if (usual != u"SR") QCOMPARE(pressure(lf, u"SR"_s), base);
        else QVERIFY(pressure(lf, u"SRM"_s) != base);  // small rifle types keep their own values
        // kept in the own format, not in the export
        QCOMPARE(csr::LoadFile::parse(lf.toXml(csr::FileFormat::Reload))->caliber.text(u"primerref"), usual);
        QVERIFY(!csr::LoadFile::parse(lf.toXml(csr::FileFormat::Original))->caliber.find(u"primerref"));
    }
    // a load without the reference: its own primer becomes it, the result stays
    csr::LoadFile old = csr::buildLoad(caliber(u"2 rimmed"_s, u"SPM"_s, 3100.0), bullet, powder, params);
    old.caliber.set(u"primer", u"SP"_s);
    std::erase_if(old.caliber.entries(), [](const csr::Entry &e) { return e.name == u"primerref"; });
    const double before = pressure(old, u"SP"_s);
    QVERIFY(!csr::ensurePrimer(old));
    QCOMPARE(old.caliber.text(u"primerref"), u"SP"_s);
    QCOMPARE(pressure(old, u"SP"_s), before);
    QCOMPARE(pressure(old, u"SPM"_s), before);
    // another cartridge brings its own usual primer
    csr::applyCaliber(old, caliber(u"1 rimless"_s, u"SR"_s, 4000.0), {}, false);
    QCOMPARE(old.caliber.text(u"primerref"), u"SR"_s);
}

// Every Sebert factor in 0..1 (0 included) is kept when a load is opened and used as it is; values outside become 0.25. A new load of a
// record without a factor gets 0.25.
void CoreTest::sebertBetweenZeroAndOneIsKept()
{
    const QVariantMap caliber{{u"cipname"_s, u"308 Win."_s},
                              {u"ciptype"_s, u"1 rimless"_s},
                              {u"P1"_s, 11.96},
                              {u"L3"_s, 51.18},
                              {u"V"_s, 56.0},
                              {u"c_Z"_s, 7.82},
                              {u"c_Q"_s, 47.5},
                              {u"Pmax"_s, 4150.0},
                              {u"G1"_s, 7.85}};
    const QVariantMap bullet{{u"mname"_s, u"Test"_s}, {u"pname"_s, u"FMJ"_s}, {u"gdia"_s, 7.82}, {u"glen"_s, 30.0}, {u"gmass"_s, 150.0}};
    const QVariantMap powder{{u"mname"_s, u"Test"_s}, {u"pname"_s, u"P"_s}, {u"Ba"_s, 0.5},   {u"Qex"_s, 3800.0},
                             {u"k"_s, 1.24},          {u"pc"_s, 1600.0},    {u"pcd"_s, 900.0}};
    csr::LoadFile lf = csr::buildLoad(caliber, bullet, powder);
    QCOMPARE(lf.caliber.number(u"sebert"), csr::kDefaultSebert);  // the record has none
    for (const double v : {0.0, 0.33, 1.0})
    {
        lf.caliber.set(u"sebert", v);
        QVERIFY(!csr::ensureSebert(lf));
        QCOMPARE(lf.caliber.number(u"sebert"), v);
        const csr::SimInput in = csr::SimInput::fromLoad(lf);
        QCOMPARE(in.sebert, v);
        QCOMPARE(csr::report::buildData(lf, in, csr::SimResult{}, {}).find(u"work.sebert"_s)->number, v);
    }
    for (const char16_t *bad : {u"1.5", u"-0.2", u"x"})
    {
        lf.caliber.set(u"sebert", QString::fromUtf16(bad));
        QVERIFY(csr::ensureSebert(lf));
        QCOMPARE(lf.caliber.number(u"sebert"), csr::kDefaultSebert);
    }
}

// The bullet material: a lead bullet (gmaterial "lead") of a rifle cartridge slides with less friction in the physical model, so it is
// faster than the same jacketed bullet; a handgun's lead bullet keeps the jacketed friction. The material goes from the record into the
// load, survives a *.csrload, is left out of the *.grtload export, and an older load gets the entry empty (jacketed, same results).
void CoreTest::leadBulletSlidesMoreEasily()
{
    const QVariantMap caliber{{u"cipname"_s, u"308 Win."_s},
                              {u"ciptype"_s, u"1 rimless"_s},
                              {u"P1"_s, 11.96},
                              {u"L3"_s, 51.18},
                              {u"V"_s, 56.0},
                              {u"c_Z"_s, 7.82},
                              {u"c_Q"_s, 47.5},
                              {u"Pmax"_s, 4150.0},
                              {u"G1"_s, 7.85}};
    QVariantMap bullet{{u"mname"_s, u"Lyman"_s}, {u"pname"_s, u"#311291"_s}, {u"gdia"_s, 7.85}, {u"glen"_s, 28.0}, {u"gmass"_s, 170.0}};
    const QVariantMap powder{{u"mname"_s, u"Test"_s}, {u"pname"_s, u"P"_s}, {u"Ba"_s, 0.9},   {u"Qex"_s, 3800.0},
                             {u"k"_s, 1.24},          {u"pc"_s, 1600.0},    {u"pcd"_s, 900.0}};
    const csr::LoadParams params{.charge_g = 1.2, .barrelLength_mm = 610.0};
    const csr::Calibration cal = csr::calibrationFor(csr::CalibrationProfile::Physical);
    QVERIFY(cal.leadSlideFactor > 0.0 && cal.leadSlideFactor < 1.0);

    const csr::LoadFile jacketed = csr::buildLoad(caliber, bullet, powder, params);
    QVERIFY(jacketed.projectile.find(u"gmaterial"));
    QVERIFY(jacketed.projectile.text(u"gmaterial").isEmpty());
    bullet.insert(u"gmaterial"_s, u"Lead"_s);  // the case does not matter
    const csr::LoadFile lead = csr::buildLoad(caliber, bullet, powder, params);
    QCOMPARE(lead.projectile.text(u"gmaterial"), u"lead"_s);
    const csr::SimInput inJ = csr::SimInput::fromLoad(jacketed), inL = csr::SimInput::fromLoad(lead);
    QVERIFY(!inJ.leadBullet && inL.leadBullet);
    const csr::SimResult rJ = csr::simulate(inJ, cal), rL = csr::simulate(inL, cal);
    QVERIFY(rJ.ok() && rL.ok());
    QVERIFY(rL.muzzleVelocity_ms > rJ.muzzleVelocity_ms);
    QVERIFY(rL.frictionForce_N < rJ.frictionForce_N);
    // the original's model has no material
    const csr::Calibration original = csr::calibrationFor(csr::CalibrationProfile::Original);
    QCOMPARE(csr::simulate(inL, original).muzzleVelocity_ms, csr::simulate(inJ, original).muzzleVelocity_ms);
    // a handgun's lead bullet slides with half the jacketed stress (leadSlideFactorHandgun, fitted on the Lyman 50th cast and MidwayUSA lead loads);
    // the material still sets the density of the nose estimate, so compare with the one-calibre nose
    csr::SimInput handJ = inJ, handL = inL;
    handJ.handgun = handL.handgun = true;
    csr::Calibration oneCalibre = cal;
    oneCalibre.noseFromMass = 0.0;
    QVERIFY(csr::simulate(handL, oneCalibre).muzzleVelocity_ms > csr::simulate(handJ, oneCalibre).muzzleVelocity_ms);
    oneCalibre.leadSlideFactorHandgun = 1.0;  // the jacketed friction: the same velocity
    QCOMPARE(csr::simulate(handL, oneCalibre).muzzleVelocity_ms, csr::simulate(handJ, oneCalibre).muzzleVelocity_ms);

    // *.csrload keeps it, the *.grtload export leaves it out
    const auto own = csr::LoadFile::parse(lead.toXml(csr::FileFormat::Reload));
    QVERIFY(own);
    QCOMPARE(own->projectile.text(u"gmaterial"), u"lead"_s);
    const QByteArray exported = lead.toXml(csr::FileFormat::Original);
    QVERIFY(!exported.contains("gmaterial"));
    // a load without the entry (older version, the original): added empty, with its description; only once
    auto old = csr::LoadFile::parse(exported);
    QVERIFY(old && !old->projectile.find(u"gmaterial"));
    QVERIFY(csr::ensureBulletMaterial(*old));
    QVERIFY(old->projectile.find(u"gmaterial") && old->projectile.text(u"gmaterial").isEmpty());
    QVERIFY(!old->projectile.find(u"gmaterial")->descr.isEmpty());
    QVERIFY(!csr::ensureBulletMaterial(*old));
    QVERIFY(!csr::SimInput::fromLoad(*old).leadBullet);
}

QTEST_GUILESS_MAIN(CoreTest)
#include "tst_core.moc"
