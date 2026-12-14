//
// Created by bobini on 23.08.23.
//

#ifndef RHYTHMGAME_CHARTDATAFACTORY_H
#define RHYTHMGAME_CHARTDATAFACTORY_H

#include "charts/ChartData.h"
#include "charts/BmsNotesData.h"
#include "charts/BmsNotes.h"
#include <atomic>

namespace library {
class SongAssetStore;
} // namespace library

namespace charts {

class ChartDataFactory
{
    static auto loadFile(const QUrl& chartPath) -> std::string;
    static auto convertToQList(
      const std::vector<charts::BmsNotesData::Note>& column)
      -> QVector<charts::Note>;

  public:
    static auto isChartFile(const std::filesystem::path& path) -> bool;
    using RandomGenerator = std::function<charts::ParsedBmsChart::RandomRange(
      charts::ParsedBmsChart::RandomRange)>;
    struct ChartComponents
    {
        std::unique_ptr<charts::ChartData> chartData;
        charts::BmsNotesData notesData;
        std::unordered_map<uint64_t, std::filesystem::path> wavs;
        std::unordered_map<uint64_t, std::filesystem::path> bmps;

        ChartComponents(
          std::unique_ptr<charts::ChartData> initialChartData,
          charts::BmsNotesData initialNotesData,
          std::unordered_map<uint64_t, std::filesystem::path> initialWavs,
          std::unordered_map<uint64_t, std::filesystem::path> initialBmps);
        ChartComponents(const ChartComponents& other);
        ~ChartComponents() = default;
        // MSVC's unordered_map move can allocate. Keep the inferred exception
        // specification. NOLINTNEXTLINE(performance-noexcept-move-constructor)
        ChartComponents(ChartComponents&&) = default;
        auto operator=(const ChartComponents& other) -> ChartComponents&;
        auto operator=(ChartComponents&&) -> ChartComponents& = default;
    };
    static auto makeNotes(
      const std::array<std::vector<charts::BmsNotesData::Note>,
                       charts::BmsNotesData::columnNumber>& notes,
      const std::vector<charts::BmsNotesData::Time>& barLines)
      -> std::unique_ptr<charts::BmsNotes>;
    void handleImplicitSubtitle(QString& title, QString& subtitle) const;
    auto loadChartData(const std::filesystem::path& chartPath,
                       RandomGenerator randomGenerator,
                       int64_t directory = 0) const -> ChartComponents;
    auto loadChartData(library::SongAssetStore& assets,
                       const std::filesystem::path& path,
                       RandomGenerator randomGenerator,
                       std::atomic_bool* stop = nullptr) const
      -> ChartComponents;
    auto loadChartData(std::string_view chart,
                       const std::filesystem::path& virtualChartPath,
                       RandomGenerator randomGenerator,
                       int64_t directory = 0) const -> ChartComponents;
    auto loadBmsonChartData(const std::filesystem::path& chartPath,
                            int64_t directory = 0) const -> ChartComponents;
    auto loadBmsonChartData(std::string_view fileContent,
                            const std::filesystem::path& virtualChartPath,
                            int64_t directory = 0) const -> ChartComponents;

  private:
    struct ChartMetadata
    {
        QString title;
        QString artist;
        QString subtitle;
        QString subartist;
        QString genre;
        QString stageFile;
        QString banner;
        QString backBmp;
        bool popn = false;
        double rank = 75.0;
        double total = -1.0; // negative means "use default"
        int playLevel = 1;
        int difficulty = 1;
        bool isRandom = false;
        QList<qint64> randomSequence;
        QString sha256;
        QString md5;
    };
    static auto buildChartComponents(
      charts::BmsNotesData calculatedNotesData,
      ChartMetadata metadata,
      std::unordered_map<uint64_t, std::filesystem::path> wavs,
      std::unordered_map<uint64_t, std::filesystem::path> bmps,
      const std::filesystem::path& chartPath,
      int64_t directory,
      bool bmson) -> ChartComponents;
};

} // namespace charts

#endif // RHYTHMGAME_CHARTDATAFACTORY_H
