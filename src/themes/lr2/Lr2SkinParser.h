#pragma once

#include <QString>
#include <QSet>
#include <QVariant>
#include <QList>
#include <QMap>
#include <QMetaType>
#include <QVariantList>

#include <memory>

namespace themes::lr2 {

struct Lr2Dst
{
    Q_GADGET
    Q_PROPERTY(int time MEMBER time)
    Q_PROPERTY(int x MEMBER x)
    Q_PROPERTY(int y MEMBER y)
    Q_PROPERTY(int w MEMBER w)
    Q_PROPERTY(int h MEMBER h)
    Q_PROPERTY(int acc MEMBER acc)
    Q_PROPERTY(int a MEMBER a)
    Q_PROPERTY(int r MEMBER r)
    Q_PROPERTY(int g MEMBER g)
    Q_PROPERTY(int b MEMBER b)
    Q_PROPERTY(int blend MEMBER blend)
    Q_PROPERTY(int filter MEMBER filter)
    Q_PROPERTY(int angle MEMBER angle)
    Q_PROPERTY(int center MEMBER center)
    Q_PROPERTY(int sortId MEMBER sortId)
    Q_PROPERTY(int loop MEMBER loop)
    Q_PROPERTY(int timer MEMBER timer)
    Q_PROPERTY(int op1 MEMBER op1)
    Q_PROPERTY(int op2 MEMBER op2)
    Q_PROPERTY(int op3 MEMBER op3)
    Q_PROPERTY(int op4 MEMBER op4)
    Q_PROPERTY(QVariantList offsets MEMBER offsets)
  public:
    int time = 0;
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
    int acc = 0;
    int a = 255;
    int r = 255;
    int g = 255;
    int b = 255;
    int blend = 0;
    int filter = 0;
    int angle = 0;
    int center = 0;
    int sortId = 0;
    int loop = 0;
    int timer = 0;
    int op1 = 0;
    int op2 = 0;
    int op3 = 0;
    int op4 = 0;
    QVariantList offsets;

    bool operator==(const Lr2Dst&) const = default;
};

struct Lr2SrcImage
{
    Q_GADGET
    Q_PROPERTY(int gr MEMBER gr)
    Q_PROPERTY(int x MEMBER x)
    Q_PROPERTY(int y MEMBER y)
    Q_PROPERTY(int w MEMBER w)
    Q_PROPERTY(int h MEMBER h)
    Q_PROPERTY(int div_x MEMBER divX)
    Q_PROPERTY(int div_y MEMBER divY)
    Q_PROPERTY(int cycle MEMBER cycle)
    Q_PROPERTY(int timer MEMBER timer)
    Q_PROPERTY(int op1 MEMBER op1)
    Q_PROPERTY(int op2 MEMBER op2)
    Q_PROPERTY(int op3 MEMBER op3)
    Q_PROPERTY(int op4 MEMBER op4)
    Q_PROPERTY(int resultChartType MEMBER resultChartType)
    Q_PROPERTY(int resultChartIndex MEMBER resultChartIndex)
    Q_PROPERTY(bool button MEMBER button)
    Q_PROPERTY(int buttonId MEMBER buttonId)
    Q_PROPERTY(int buttonClick MEMBER buttonClick)
    Q_PROPERTY(int buttonPanel MEMBER buttonPanel)
    Q_PROPERTY(int buttonPlusOnly MEMBER buttonPlusOnly)
    Q_PROPERTY(bool onMouse MEMBER onMouse)
    Q_PROPERTY(int hoverPanel MEMBER hoverPanel)
    Q_PROPERTY(int hoverX MEMBER hoverX)
    Q_PROPERTY(int hoverY MEMBER hoverY)
    Q_PROPERTY(int hoverW MEMBER hoverW)
    Q_PROPERTY(int hoverH MEMBER hoverH)
    Q_PROPERTY(bool mouseCursor MEMBER mouseCursor)
    Q_PROPERTY(bool slider MEMBER slider)
    Q_PROPERTY(int sliderDirection MEMBER sliderDirection)
    Q_PROPERTY(int sliderRange MEMBER sliderRange)
    Q_PROPERTY(int sliderType MEMBER sliderType)
    Q_PROPERTY(int sliderDisabled MEMBER sliderDisabled)
    Q_PROPERTY(bool sliderRefNumber MEMBER sliderRefNumber)
    Q_PROPERTY(int sliderMinValue MEMBER sliderMinValue)
    Q_PROPERTY(int sliderMaxValue MEMBER sliderMaxValue)
    Q_PROPERTY(bool imageSet MEMBER imageSet)
    Q_PROPERTY(int imageSetRef MEMBER imageSetRef)
    Q_PROPERTY(QVariantList imageSetSources MEMBER imageSetSources)
    Q_PROPERTY(bool hiddenCover MEMBER hiddenCover)
    Q_PROPERTY(bool liftCover MEMBER liftCover)
    Q_PROPERTY(int hiddenDisappearLine MEMBER hiddenDisappearLine)
    Q_PROPERTY(
      bool hiddenDisappearLineLinkLift MEMBER hiddenDisappearLineLinkLift)
    Q_PROPERTY(bool grooveGaugeEx MEMBER grooveGaugeEx)
    Q_PROPERTY(int gaugeAnimationType MEMBER gaugeAnimationType)
    Q_PROPERTY(int gaugeAnimationRange MEMBER gaugeAnimationRange)
    Q_PROPERTY(int gaugeAnimationCycle MEMBER gaugeAnimationCycle)
    Q_PROPERTY(bool nowJudge MEMBER nowJudge)
    Q_PROPERTY(int specialType MEMBER specialType)
    Q_PROPERTY(int side MEMBER side)
    Q_PROPERTY(int judgementIndex MEMBER judgementIndex)
    Q_PROPERTY(QString debugLabel MEMBER debugLabel)
    Q_PROPERTY(QString source MEMBER source)
  public:
    enum SpecialType
    {
        None = 0,
        StageFile = 1,
        SolidBlack = 2,
        BackBmp = 3,
        Banner = 4,
        SolidWhite = 5
    };

    int gr = 0;
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
    int divX = 1;
    int divY = 1;
    int cycle = 0;
    int timer = 0;
    int op1 = 0;
    int op2 = 0;
    int op3 = 0;
    int op4 = 0;
    int resultChartType = 0;
    int resultChartIndex = 0;
    bool button = false;
    int buttonId = 0;
    int buttonClick = 0;
    int buttonPanel = 0;
    int buttonPlusOnly = 0;
    bool onMouse = false;
    int hoverPanel = 0;
    int hoverX = 0;
    int hoverY = 0;
    int hoverW = 0;
    int hoverH = 0;
    bool mouseCursor = false;
    bool slider = false;
    int sliderDirection = 0;
    int sliderRange = 0;
    int sliderType = 0;
    int sliderDisabled = 0;
    bool sliderRefNumber = false;
    int sliderMinValue = 0;
    int sliderMaxValue = 0;
    bool imageSet = false;
    int imageSetRef = 0;
    QVariantList imageSetSources;
    bool hiddenCover = false;
    bool liftCover = false;
    int hiddenDisappearLine = -1;
    bool hiddenDisappearLineLinkLift = true;
    bool grooveGaugeEx = false;
    int gaugeAnimationType = 0;
    int gaugeAnimationRange = 0;
    int gaugeAnimationCycle = 0;
    bool nowJudge = false;
    int specialType = None;
    int side = 0;
    int judgementIndex = -1;
    QString debugLabel;
    QString source;

    bool operator==(const Lr2SrcImage&) const = default;
};

struct Lr2SrcBga
{
    Q_GADGET
    Q_PROPERTY(int noBase MEMBER noBase)
    Q_PROPERTY(int noLayer MEMBER noLayer)
    Q_PROPERTY(int noPoor MEMBER noPoor)
  public:
    int noBase = 0;
    int noLayer = 0;
    int noPoor = 0;

    bool operator==(const Lr2SrcBga&) const = default;
};

struct Lr2SrcNumber
{
    Q_GADGET
    Q_PROPERTY(int gr MEMBER gr)
    Q_PROPERTY(int x MEMBER x)
    Q_PROPERTY(int y MEMBER y)
    Q_PROPERTY(int w MEMBER w)
    Q_PROPERTY(int h MEMBER h)
    Q_PROPERTY(int div_x MEMBER divX)
    Q_PROPERTY(int div_y MEMBER divY)
    Q_PROPERTY(int cycle MEMBER cycle)
    Q_PROPERTY(int timer MEMBER timer)
    Q_PROPERTY(int num MEMBER num)
    Q_PROPERTY(int align MEMBER align)
    Q_PROPERTY(int keta MEMBER keta)
    Q_PROPERTY(int zeropadding MEMBER zeropadding)
    Q_PROPERTY(bool signWithinDigits MEMBER signWithinDigits)
    Q_PROPERTY(bool nowCombo MEMBER nowCombo)
    Q_PROPERTY(int side MEMBER side)
    Q_PROPERTY(int judgementIndex MEMBER judgementIndex)
    Q_PROPERTY(QString source MEMBER source)
  public:
    int gr = 0;
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
    int divX = 1;
    int divY = 1;
    int cycle = 0;
    int timer = 0;
    int num = 0;
    int align = 0;
    int keta = 0;
    int zeropadding = -1;
    bool signWithinDigits = false;
    bool nowCombo = false;
    int side = 0;
    int judgementIndex = -1;
    QString source;

    bool operator==(const Lr2SrcNumber&) const = default;
};

struct Lr2SrcText
{
    Q_GADGET
    Q_PROPERTY(int font MEMBER font)
    Q_PROPERTY(int st MEMBER st)
    Q_PROPERTY(int align MEMBER align)
    Q_PROPERTY(int edit MEMBER edit)
    Q_PROPERTY(int panel MEMBER panel)
    Q_PROPERTY(QString fontPath MEMBER fontPath)
    Q_PROPERTY(QString fontFamily MEMBER fontFamily)
    Q_PROPERTY(int fontSize MEMBER fontSize)
    Q_PROPERTY(int fontThickness MEMBER fontThickness)
    Q_PROPERTY(int fontType MEMBER fontType)
    Q_PROPERTY(bool bitmapFont MEMBER bitmapFont)
    Q_PROPERTY(bool readme MEMBER readme)
    Q_PROPERTY(int readmeId MEMBER readmeId)
    Q_PROPERTY(int readmeLineSpacing MEMBER readmeLineSpacing)
  public:
    int font = 0;
    int st = 0;
    int align = 0;
    int edit = 0;
    int panel = 0;
    QString fontPath;
    QString fontFamily;
    int fontSize = 0;
    int fontThickness = 0;
    int fontType = 0;
    bool bitmapFont = false;
    bool readme = false;
    int readmeId = 0;
    int readmeLineSpacing = 18;

    bool operator==(const Lr2SrcText&) const = default;
};

struct Lr2SrcBarImage
{
    Q_GADGET
    Q_PROPERTY(int kind MEMBER kind)
    Q_PROPERTY(int row MEMBER row)
    Q_PROPERTY(int variant MEMBER variant)
    Q_PROPERTY(QVariant source MEMBER source)
    Q_PROPERTY(QVariantList sources MEMBER sources)
  public:
    enum Kind
    {
        BodyOff = 0,
        BodyOn = 1,
        Flash = 2,
        Lamp = 3,
        MyLamp = 4,
        RivalLamp = 5,
        Rank = 6,
        Rival = 7,
        Label = 8
    };

    int kind = BodyOff;
    int row = -1;
    int variant = 0;
    QVariant source;
    QVariantList sources;

    bool operator==(const Lr2SrcBarImage&) const = default;
};

struct Lr2SrcBarText
{
    Q_GADGET
    Q_PROPERTY(int titleType MEMBER titleType)
    Q_PROPERTY(int font MEMBER font)
    Q_PROPERTY(int st MEMBER st)
    Q_PROPERTY(int align MEMBER align)
    Q_PROPERTY(int edit MEMBER edit)
    Q_PROPERTY(int panel MEMBER panel)
    Q_PROPERTY(QString fontPath MEMBER fontPath)
    Q_PROPERTY(QString fontFamily MEMBER fontFamily)
    Q_PROPERTY(int fontSize MEMBER fontSize)
    Q_PROPERTY(int fontThickness MEMBER fontThickness)
    Q_PROPERTY(int fontType MEMBER fontType)
    Q_PROPERTY(bool bitmapFont MEMBER bitmapFont)
  public:
    int titleType = 0;
    int font = 0;
    int st = 0;
    int align = 0;
    int edit = 0;
    int panel = 0;
    QString fontPath;
    QString fontFamily;
    int fontSize = 0;
    int fontThickness = 0;
    int fontType = 0;
    bool bitmapFont = false;

    bool operator==(const Lr2SrcBarText&) const = default;
};

struct Lr2SrcBarNumber
{
    Q_GADGET
    Q_PROPERTY(int kind MEMBER kind)
    Q_PROPERTY(int variant MEMBER variant)
    Q_PROPERTY(QVariant source MEMBER source)
  public:
    enum Kind
    {
        Level = 0
    };

    int kind = Level;
    int variant = 0;
    QVariant source;

    bool operator==(const Lr2SrcBarNumber&) const = default;
};

struct Lr2SrcBarGraph
{
    Q_GADGET
    Q_PROPERTY(int gr MEMBER gr)
    Q_PROPERTY(int x MEMBER x)
    Q_PROPERTY(int y MEMBER y)
    Q_PROPERTY(int w MEMBER w)
    Q_PROPERTY(int h MEMBER h)
    Q_PROPERTY(int div_x MEMBER divX)
    Q_PROPERTY(int div_y MEMBER divY)
    Q_PROPERTY(int cycle MEMBER cycle)
    Q_PROPERTY(int timer MEMBER timer)
    Q_PROPERTY(int graphType MEMBER graphType)
    Q_PROPERTY(int direction MEMBER direction)
    Q_PROPERTY(int specialType MEMBER specialType)
    Q_PROPERTY(QString source MEMBER source)
  public:
    int gr = 0;
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
    int divX = 1;
    int divY = 1;
    int cycle = 0;
    int timer = 0;
    int graphType = 0;
    int direction = 0;
    int specialType = Lr2SrcImage::None;
    QString source;

    bool operator==(const Lr2SrcBarGraph&) const = default;
};

struct Lr2SrcNoteChart
{
    Q_GADGET
    Q_PROPERTY(int chartType MEMBER chartType)
    Q_PROPERTY(int playerSide MEMBER playerSide)
    Q_PROPERTY(int fieldW MEMBER fieldW)
    Q_PROPERTY(int fieldH MEMBER fieldH)
    Q_PROPERTY(int start MEMBER start)
    Q_PROPERTY(int end MEMBER end)
    Q_PROPERTY(int delay MEMBER delay)
    Q_PROPERTY(int backTexOff MEMBER backTexOff)
    Q_PROPERTY(int orderReverse MEMBER orderReverse)
    Q_PROPERTY(int noGap MEMBER noGap)
    Q_PROPERTY(int noGapX MEMBER noGapX)
  public:
    int chartType = 0;
    int playerSide = 1;
    int fieldW = 1;
    int fieldH = 1;
    int start = 0;
    int end = 0;
    int delay = 500;
    int backTexOff = 0;
    int orderReverse = 0;
    int noGap = 0;
    int noGapX = 0;

    bool operator==(const Lr2SrcNoteChart&) const = default;
};

struct Lr2SrcBpmChart
{
    Q_GADGET
    Q_PROPERTY(int fieldW MEMBER fieldW)
    Q_PROPERTY(int fieldH MEMBER fieldH)
    Q_PROPERTY(int delay MEMBER delay)
    Q_PROPERTY(int lineWidth MEMBER lineWidth)
    Q_PROPERTY(QString mainBpmColor MEMBER mainBpmColor)
    Q_PROPERTY(QString minBpmColor MEMBER minBpmColor)
    Q_PROPERTY(QString maxBpmColor MEMBER maxBpmColor)
    Q_PROPERTY(QString otherBpmColor MEMBER otherBpmColor)
    Q_PROPERTY(QString stopLineColor MEMBER stopLineColor)
    Q_PROPERTY(QString transitionLineColor MEMBER transitionLineColor)
  public:
    int fieldW = 1;
    int fieldH = 1;
    int delay = 0;
    int lineWidth = 2;
    QString mainBpmColor = QStringLiteral("00ff00");
    QString minBpmColor = QStringLiteral("0000ff");
    QString maxBpmColor = QStringLiteral("ff0000");
    QString otherBpmColor = QStringLiteral("ffff00");
    QString stopLineColor = QStringLiteral("ff00ff");
    QString transitionLineColor = QStringLiteral("7f7f7f");

    bool operator==(const Lr2SrcBpmChart&) const = default;
};

struct Lr2SrcTimingChart
{
    Q_GADGET
    Q_PROPERTY(int playerSide MEMBER playerSide)
    Q_PROPERTY(int fieldW MEMBER fieldW)
    Q_PROPERTY(int fieldH MEMBER fieldH)
    Q_PROPERTY(int lineWidth MEMBER lineWidth)
    Q_PROPERTY(QString graphColor MEMBER graphColor)
    Q_PROPERTY(QString averageColor MEMBER averageColor)
    Q_PROPERTY(QString devColor MEMBER devColor)
    Q_PROPERTY(QString pgColor MEMBER pgColor)
    Q_PROPERTY(QString grColor MEMBER grColor)
    Q_PROPERTY(QString gdColor MEMBER gdColor)
    Q_PROPERTY(QString bdColor MEMBER bdColor)
    Q_PROPERTY(QString prColor MEMBER prColor)
    Q_PROPERTY(int drawAverage MEMBER drawAverage)
    Q_PROPERTY(int drawDev MEMBER drawDev)
  public:
    int playerSide = 1;
    int fieldW = 1;
    int fieldH = 1;
    int lineWidth = 1;
    QString graphColor = QStringLiteral("ffffff");
    QString averageColor = QStringLiteral("ff0000");
    QString devColor = QStringLiteral("0000ff");
    QString pgColor = QStringLiteral("0088ff");
    QString grColor = QStringLiteral("00ff88");
    QString gdColor = QStringLiteral("ffff00");
    QString bdColor = QStringLiteral("ff8800");
    QString prColor = QStringLiteral("ff0000");
    int drawAverage = 1;
    int drawDev = 1;

    bool operator==(const Lr2SrcTimingChart&) const = default;
};

struct Lr2SrcTimingVisualizer
{
    Q_GADGET
    Q_PROPERTY(int playerSide MEMBER playerSide)
    Q_PROPERTY(int fieldW MEMBER fieldW)
    Q_PROPERTY(int fieldH MEMBER fieldH)
    Q_PROPERTY(int judgeWidthMillis MEMBER judgeWidthMillis)
    Q_PROPERTY(int lineWidth MEMBER lineWidth)
    Q_PROPERTY(QString lineColor MEMBER lineColor)
    Q_PROPERTY(QString centerColor MEMBER centerColor)
    Q_PROPERTY(QString pgColor MEMBER pgColor)
    Q_PROPERTY(QString grColor MEMBER grColor)
    Q_PROPERTY(QString gdColor MEMBER gdColor)
    Q_PROPERTY(QString bdColor MEMBER bdColor)
    Q_PROPERTY(QString prColor MEMBER prColor)
    Q_PROPERTY(int transparent MEMBER transparent)
    Q_PROPERTY(int drawDecay MEMBER drawDecay)
  public:
    int playerSide = 1;
    int fieldW = 1;
    int fieldH = 1;
    int judgeWidthMillis = 250;
    int lineWidth = 1;
    QString lineColor = QStringLiteral("00ff00ff");
    QString centerColor = QStringLiteral("ffffffff");
    QString pgColor = QStringLiteral("0088ffcc");
    QString grColor = QStringLiteral("00ff88cc");
    QString gdColor = QStringLiteral("ffff00cc");
    QString bdColor = QStringLiteral("ff8800cc");
    QString prColor = QStringLiteral("ff0000cc");
    int transparent = 0;
    int drawDecay = 0;

    bool operator==(const Lr2SrcTimingVisualizer&) const = default;
};

struct Lr2Element
{
    Q_GADGET
    Q_PROPERTY(int type MEMBER type)
    Q_PROPERTY(QVariant src MEMBER src)
    Q_PROPERTY(QVariantList dsts MEMBER dsts)
  public:
    // 0=image, 1=number, 2=text, 3=bar image, 4=bar text,
    // 5=bar number, 6=bargraph, 7=BGA, 8=play notes, 9=groove gauge,
    // 10=result gauge/score chart, 11=note chart, 12=BPM chart,
    // 13=select bar folder distribution graph, 14=timing distribution chart,
    // 15=timing visualizer, 16=POMYU character layer
    int type = -1;
    QVariant src;
    QVariantList dsts;

    bool operator==(const Lr2Element&) const = default;
};

struct Lr2PlayOptions
{
    int judgeRegions = 1;
    int judgeTimer = -1;
    int noteExpansionWidth = 100;
    int noteExpansionHeight = 100;
    int missedNoteY = -1;
    bool maxJudge3 = false;
    QVariantList pomyuCycles;

    bool operator==(const Lr2PlayOptions&) const = default;
};

struct Lr2SkinData
{
    QSet<QString> dependencies;
    QSet<QString> missingInputs;
    QVariantMap randomChoices;
    Lr2PlayOptions playOptions;
    QList<Lr2Element> elements;
    int skinWidth = 640;
    int skinHeight = 480;
    QVariantList activeOptions;
    QVariantList usedOptions;
    QVariantList usedElementOptions;
    QVariantList conditionOptions;
    QVariantList barLampVariants;
    QVariantList barLevelVariants;
    QVariantList barRows;
    QVariantList barBodyTypes;
    QVariantList barTitleTypes;
    QVariantList helpFiles;
    QString transColor = "#000000";
    bool hasTransColor = false;
    QString laneCoverSource;
    bool reloadBanner = false;
    int startInput = 0;
    int sceneTime = 0;
    int loadStart = 0;
    int loadEnd = 0;
    int playStart = 2000;
    int fadeOut = 0;
    int finishMargin = 0;
    int skip = 0;
    int barCenter = 0;
    int barAvailableStart = 0;
    int barAvailableEnd = -1;
    QVariantList noteSources;
    QVariantList mineSources;
    QVariantList lnStartSources;
    QVariantList lnEndSources;
    QVariantList lnBodySources;
    QVariantList lnBodyActiveSources;
    QVariantList autoNoteSources;
    QVariantList autoMineSources;
    QVariantList autoLnStartSources;
    QVariantList autoLnEndSources;
    QVariantList autoLnBodySources;
    QVariantList autoLnBodyActiveSources;
    QVariantList noteDsts;
    QVariantList lineSources;
    QVariantList lineDsts;
};

class Lr2SkinDefinition
{
  public:
    struct Data;

    Lr2SkinDefinition() = default;

    [[nodiscard]] bool isValid() const;

  private:
    explicit Lr2SkinDefinition(std::shared_ptr<const Data> data);

    std::shared_ptr<const Data> dataValue;

    friend class Lr2SkinParser;
};

class Lr2SkinParser
{
  public:
    static Lr2SkinDefinition compile(const QString& path);
    static Lr2SkinData materialize(const Lr2SkinDefinition& definition,
                                   const QVariantMap& settingValues = {},
                                   const QVariantList& activeOptions = {});
    static QList<Lr2Element> parse(const QString& path,
                                   const QVariantMap& settingValues = {},
                                   const QVariantList& activeOptions = {});
    static Lr2SkinData parseData(const QString& path,
                                 const QVariantMap& settingValues = {},
                                 const QVariantList& activeOptions = {});
};

auto
resolvePath(const QString& path) -> QString;

} // namespace themes::lr2
