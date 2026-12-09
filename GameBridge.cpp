#include "GameBridge.h"

#include <QDateTime>
#include <QCryptographicHash>
#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLineF>
#include <QHash>
#include <QPointF>
#include <QSaveFile>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <QCoreApplication>
#include <QDebug>
#include <QtConcurrent/QtConcurrentRun>
#include <QtMath>
#include <QVariant>

#include <algorithm>
#include <cmath>
#include <limits>
#include <sstream>

namespace {

constexpr qreal kHalfHexWidth = 86.6025403784;
constexpr qreal kQuarterHexHeight = 50.0;
constexpr qreal kHalfHexHeight = 100.0;

QString savePath()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .filePath(QStringLiteral("saved-game.dat"));
}

QString writeSave(const QString& path, const QByteArray& payload)
{
    if (!QDir().mkpath(QFileInfo(path).absolutePath()))
        return QStringLiteral("Не удалось подготовить каталог сохранения.");
    const QByteArray data = QByteArray("CATANSAVE1", 10) +
        QCryptographicHash::hash(payload, QCryptographicHash::Sha256) + payload;
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit())
        return QStringLiteral("Не удалось сохранить игру: %1").arg(file.errorString());
    return {};
}

QPointF cornerOffset(int index)
{
    switch (index) {
    case 0: return QPointF(kHalfHexWidth, kQuarterHexHeight);
    case 1: return QPointF(0.0, kHalfHexHeight);
    case 2: return QPointF(-kHalfHexWidth, kQuarterHexHeight);
    case 3: return QPointF(kHalfHexWidth, -kQuarterHexHeight);
    case 4: return QPointF(0.0, -kHalfHexHeight);
    default: return QPointF(-kHalfHexWidth, -kQuarterHexHeight);
    }
}

qreal boardScale(qreal width, qreal height, int rows, int columns)
{
    const qreal boardWidth = rows == Board::FIELDHEIGHT ? 1100.0 : (columns - 1) * 43.3012701892 + 200.0;
    const qreal boardHeight = rows == Board::FIELDHEIGHT ? 960.0 : (rows - 1) * 75.0 + 200.0;
    return qMax<qreal>(0.01, qMin((width - 24.0) / boardWidth, (height - 24.0) / boardHeight));
}

qreal distanceToSegment(const QPointF& point, const QPointF& start, const QPointF& end)
{
    const QPointF segment = end - start;
    const qreal lengthSquared = QPointF::dotProduct(segment, segment);
    if (lengthSquared <= 0.0) return QLineF(point, start).length();

    const qreal projection = qBound<qreal>(
        0.0,
        QPointF::dotProduct(point - start, segment) / lengthSquared,
        1.0);
    return QLineF(point, start + projection * segment).length();
}

QString resourceName(int resource)
{
    switch (static_cast<Board::Resource>(resource)) {
    case Board::Resource::WOOL: return QStringLiteral("Овца");
    case Board::Resource::ORE: return QStringLiteral("Руда");
    case Board::Resource::CLAY: return QStringLiteral("Глина");
    case Board::Resource::TREE: return QStringLiteral("Дерево");
    case Board::Resource::WHEAT: return QStringLiteral("Пшеница");
    default: return QStringLiteral("Пустыня");
    }
}

QString cardName(int card)
{
    switch (static_cast<Board::DevelopmentCard>(card)) {
    case Board::DevelopmentCard::KNIGHT: return QStringLiteral("Рыцарь");
    case Board::DevelopmentCard::VICTORY_POINT: return QStringLiteral("Очко победы");
    case Board::DevelopmentCard::ROAD_BUILDING: return QStringLiteral("Строительство дорог");
    case Board::DevelopmentCard::MONOPOLY: return QStringLiteral("Монополия");
    case Board::DevelopmentCard::INVENTION: return QStringLiteral("Изобретение");
    default: return QStringLiteral("Карта");
    }
}

bool readTradeAmounts(const QVariantList& values, Board::TradeAmounts& amounts)
{
    if (values.size() != Board::TERRITORIESNUM) return false;
    for (int i = 0; i < values.size(); ++i) {
        bool ok = false;
        const double value = values[i].toDouble(&ok);
        if (!ok || !std::isfinite(value) || std::floor(value) != value ||
            value < -std::numeric_limits<int>::max() || value > std::numeric_limits<int>::max())
            return false;
        amounts[i] = static_cast<int>(value);
    }
    return true;
}

qint64 resourceUtility(qint64 count)
{
    return 4 * qMin<qint64>(count, 1) + 3 * qBound<qint64>(0, count - 1, 1) +
           2 * qBound<qint64>(0, count - 2, 2) + qMax<qint64>(0, count - 4);
}

int botHandValue(const std::array<int, Board::TERRITORIESNUM>& hand, bool sea)
{
    const std::array<std::array<int, Board::TERRITORIESNUM>, 5> costs{{
        {{1, 0, 1, 1, 1}}, {{0, 3, 0, 0, 2}},
        {{1, 1, 0, 0, 1}}, {{0, 0, 1, 1, 0}}, {{1, 0, 0, 1, 0}}
    }};
    const int rewards[] = {32, 38, 22, 12, 12};
    int best = 0;
    for (size_t i = 0; i < costs.size(); ++i) {
        if (i == 4 && !sea) continue;
        int have = 0;
        int total = 0;
        for (size_t r = 0; r < hand.size(); ++r) {
            have += std::min(hand[r], costs[i][r]);
            total += costs[i][r];
        }
        best = std::max(best, rewards[i] * have / total + (have == total ? rewards[i] : 0));
    }
    int reserve = 0;
    for (int count : hand) reserve += std::min(count, 5);
    return best + reserve;
}

} // namespace

GameBridge::GameBridge(QObject* parent)
    : QObject(parent)
{
    QSettings settings;
    bool validMode = false;
    const int mode = settings.value(QStringLiteral("appearanceMode"), 0).toInt(&validMode);
    if (settings.status() != QSettings::NoError || !validMode || mode < 0 || mode > 2) {
        appearance_error_ = QStringLiteral("Не удалось прочитать оформление. Выбрано обычное.");
        qWarning().noquote() << appearance_error_;
    } else {
        appearance_mode_ = mode;
    }
    connect(this, &GameBridge::stateChanged, this, [this]() {
        if (!game_ || leaving_game_ || phase_ != QStringLiteral("roll")) return;
        const quint64 generation = bot_generation_;
        const int player = active_player_;
        QTimer::singleShot(0, this, [this, generation, player]() {
            if (generation == bot_generation_ && player == active_player_)
                rollDice();
        });
    });
    connect(this, &GameBridge::stateChanged, this, &GameBridge::scheduleBot);
    connect(&save_watcher_, &QFutureWatcher<QString>::finished, this, [this]() {
        save_in_progress_ = false;
        const QString error = save_watcher_.result();
        if (!error.isEmpty()) {
            qWarning().noquote() << error;
            leaving_game_ = false;
            setStatus(error);
            emit stateChanged();
        }
        startPendingSave();
        if (!saving() && leaving_game_)
            finishReturnToMenu();
        emit saveStateChanged();
    });
    connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, this, [this]() {
        if (game_ && !leaving_game_) saveGame();
    });
}

GameBridge::~GameBridge()
{
    save_watcher_.waitForFinished();
    if (save_in_progress_ && !save_watcher_.result().isEmpty())
        qWarning().noquote() << save_watcher_.result();
    if (!pending_save_.isEmpty()) {
        auto finalSave = QtConcurrent::run(writeSave, savePath(), pending_save_);
        finalSave.waitForFinished();
        if (!finalSave.result().isEmpty())
            qWarning().noquote() << finalSave.result();
    }
}

bool GameBridge::saving() const { return save_in_progress_ || !pending_save_.isEmpty(); }
bool GameBridge::leavingGame() const { return leaving_game_; }

bool GameBridge::started() const
{
    return static_cast<bool>(game_);
}

bool GameBridge::hasSavedGame() const
{
    return QFileInfo::exists(savePath());
}

QObject* GameBridge::mapEditor() { return &map_editor_; }

int GameBridge::appearanceMode() const { return appearance_mode_; }
int GameBridge::gameAppearanceMode() const { return game_ ? game_appearance_mode_ : appearance_mode_; }
QString GameBridge::appearanceError() const { return appearance_error_; }

void GameBridge::setAppearanceMode(int mode)
{
    if (mode < 0 || mode > 2) {
        appearance_error_ = QStringLiteral("Неизвестный режим оформления.");
    } else if (mode == appearance_mode_ && appearance_error_.isEmpty()) {
        return;
    } else {
        QSettings settings;
        settings.setValue(QStringLiteral("appearanceMode"), mode);
        settings.sync();
        if (settings.status() == QSettings::NoError) {
            appearance_mode_ = mode;
            appearance_error_.clear();
        } else {
            appearance_error_ = QStringLiteral("Не удалось сохранить оформление.");
        }
    }
    if (!appearance_error_.isEmpty())
        qWarning().noquote() << appearance_error_;
    emit appearanceChanged();
    if (!game_) emit gameAppearanceChanged();
}

int GameBridge::activePlayer() const
{
    return active_player_;
}

int GameBridge::playerCount() const
{
    return player_count_;
}

int GameBridge::selectedBuild() const
{
    return pending_building_;
}

bool GameBridge::balancedLayout() const
{
    return balanced_layout_;
}

int GameBridge::mapLayout() const { return map_layout_; }
QString GameBridge::customMapName() const { return custom_map_name_; }
bool GameBridge::seaMap() const { return game_ && game_->hasSea(); }
int GameBridge::boardHeight() const { return game_ ? game_->getFieldHeight() : Board::FIELDHEIGHT; }
int GameBridge::boardWidth() const { return game_ ? game_->getFieldWidth() : Board::FIELDWIDTH; }
bool GameBridge::robberOnBoard() const { return game_ && game_->getRobbersIndx() >= 0; }
bool GameBridge::pirateOnBoard() const { return game_ && game_->getPirateIndex() >= 0; }
bool GameBridge::botTurn() const {
    return game_ && phase_ != QStringLiteral("finished") && bot_count_ > 0 &&
           active_player_ > player_count_ - bot_count_;
}
int GameBridge::botCount() const { return bot_count_; }
int GameBridge::botDifficulty() const { return bot_difficulty_; }
QString GameBridge::playerName(int player) const {
    if (gameAppearanceMode() == 2) {
        switch (player) {
        case 1: return QStringLiteral("Халиф Омар");
        case 2: return QStringLiteral("Хасан ибн ас-Саббах");
        case 3: return QStringLiteral("Сулейман Великолепный");
        case 4: return QStringLiteral("Имам Хомейни");
        default: return QStringLiteral("Неизвестный игрок");
        }
    }
    switch (player) {
    case 1: return QStringLiteral("Дмитрий Донской");
    case 2: return QStringLiteral("Иван Грозный");
    case 3: return QStringLiteral("Пётр Великий");
    case 4: return QStringLiteral("Товарищ Сталин");
    default: return QStringLiteral("Неизвестный игрок");
    }
}
QStringList GameBridge::playerNames() const {
    return {playerName(1), playerName(2), playerName(3), playerName(4)};
}
int GameBridge::goldRemaining() const {
    return game_ && phase_ == QStringLiteral("gold") ? game_->getPendingGold(currentPlayerId()) : 0;
}
int GameBridge::discardRemaining() const {
    return phase_ == QStringLiteral("discard") && active_player_ < static_cast<int>(discard_remaining_.size())
        ? discard_remaining_[static_cast<size_t>(active_player_)] : 0;
}
QVariantList GameBridge::raiderVictims() const {
    QVariantList result;
    if (!game_ || phase_ != QStringLiteral("chooseVictim")) return result;
    for (const auto player : game_->raiderVictims(victim_pirate_))
        result.push_back(static_cast<int>(player));
    return result;
}

QString GameBridge::phase() const
{
    return phase_;
}

QString GameBridge::status() const
{
    return status_;
}

QVariantList GameBridge::boardCells() const
{
    QVariantList cells;
    if (!game_) return cells;

    for (int index = 0; index < game_->getHexCount(); ++index) {
        const auto& hex = game_->getHex(index);
        const int centerX = hex->getVertex(0).first - 1;
        const int centerY = hex->getVertex(0).second - 2;
        QVariantMap item;
        item.insert(QStringLiteral("kind"), QStringLiteral("hex"));
        item.insert(QStringLiteral("x"), centerX);
        item.insert(QStringLiteral("y"), centerY);
        const bool hidden = game_->isFog(index);
        item.insert(QStringLiteral("resource"), hidden ? Board::RANDOM_FOG_RESOURCE : static_cast<int>(hex->getResource()));
        item.insert(QStringLiteral("number"), hidden ? 0 : hex->getNum());
        item.insert(QStringLiteral("fog"), hidden);
        item.insert(QStringLiteral("robber"), hex->robbersIsHere());
        item.insert(QStringLiteral("pirate"), index == game_->getPirateIndex());

        QVariantList vertices;
        for (int corner = 0; corner < static_cast<int>(hex->getVertexNum()); ++corner) {
            const auto vertex = hex->getVertex(corner);
            QVariantMap point;
            point.insert(QStringLiteral("x"), vertex.first);
            point.insert(QStringLiteral("y"), vertex.second);
            vertices.push_back(point);
        }
        item.insert(QStringLiteral("vertices"), vertices);
        cells.push_back(item);
    }

    for (const auto& harbor : game_->getHarbors()) {
        if (!game_->isHarborVisible(harbor)) continue;
        QVariantMap item;
        item.insert(QStringLiteral("kind"), QStringLiteral("harbor"));
        item.insert(QStringLiteral("resource"), static_cast<int>(harbor.resource));
        item.insert(QStringLiteral("x"), harbor.hexCenter.first);
        item.insert(QStringLiteral("y"), harbor.hexCenter.second);
        QVariantList endpoints;
        for (const auto& vertex : {harbor.first, harbor.second}) {
            QVariantMap point;
            point.insert(QStringLiteral("x"), vertex.first);
            point.insert(QStringLiteral("y"), vertex.second);
            endpoints.push_back(point);
        }
        item.insert(QStringLiteral("endpoints"), endpoints);
        cells.push_back(item);
    }

    for (int x = 0; x < game_->getFieldHeight(); ++x) {
        for (int y = 0; y < game_->getFieldWidth(); ++y) {
            const auto& cell = game_->getFieldCell(x, y);
            if (!cell) continue;

            const auto type = cell->getType();
            if (type != Board::BuildingType::ROAD && type != Board::BuildingType::SHIP &&
                type != Board::BuildingType::VILLAGE &&
                type != Board::BuildingType::CITY) continue;

            QVariantMap item;
            item.insert(QStringLiteral("x"), x);
            item.insert(QStringLiteral("y"), y);
            item.insert(QStringLiteral("owner"), static_cast<int>(cell->getPlayer()));

            if (type == Board::BuildingType::ROAD || type == Board::BuildingType::SHIP) {
                item.insert(QStringLiteral("kind"), type == Board::BuildingType::SHIP
                            ? QStringLiteral("ship") : QStringLiteral("road"));
                if (type == Board::BuildingType::SHIP) {
                    const auto terrainTypes = game_->routeTerrain(x, y);
                    const bool fixedSea = map_layout_ == static_cast<int>(Board::MapLayout::CUSTOM) ||
                                          map_layout_ == static_cast<int>(Board::MapLayout::PROMISED_LAND) ||
                                          map_layout_ == static_cast<int>(Board::MapLayout::HOPE_ISLAND);
                    int routeMode = terrainTypes.empty() && !fixedSea ? gameAppearanceMode() : 0;
                    for (const auto terrain : terrainTypes) {
                        int mode = 0;
                        if (terrain == Board::Resource::DESERT) mode = 2;
                        else if (terrain == Board::Resource::TUNDRA) mode = 1;
                        else if (terrain == Board::Resource::ORIGINAL_DESERT)
                            mode = fixedSea || gameAppearanceMode() == 0 ? 2 : gameAppearanceMode();
                        else if (!fixedSea)
                            mode = gameAppearanceMode();
                        routeMode = std::max(routeMode, mode);
                    }
                    item.insert(QStringLiteral("routeMode"), routeMode);
                }
                QVariantList endpoints;
                for (int endpointIndex = 0; endpointIndex < 2; ++endpointIndex) {
                    const auto endpoint = cell->getVertex(endpointIndex);
                    QVariantMap point;
                    point.insert(QStringLiteral("x"), endpoint.first);
                    point.insert(QStringLiteral("y"), endpoint.second);
                    endpoints.push_back(point);
                }
                item.insert(QStringLiteral("endpoints"), endpoints);
            } else {
                item.insert(QStringLiteral("kind"),
                            type == Board::BuildingType::CITY
                                ? QStringLiteral("city")
                                : QStringLiteral("village"));
            }
            cells.push_back(item);
        }
    }

    return cells;
}

QVariantList GameBridge::resources() const
{
    QVariantList result;
    if (!game_) return result;

    for (int resource = 1; resource <= Board::TERRITORIESNUM; ++resource) {
        QVariantMap item;
        item.insert(QStringLiteral("id"), resource);
        item.insert(QStringLiteral("name"), resourceName(resource));
        item.insert(QStringLiteral("count"),
                    game_->getPlayerResNum(currentPlayerId(),
                                           static_cast<Board::Resource>(resource)));
        item.insert(QStringLiteral("tradeRate"),
                    game_->tradeRate(currentPlayerId(), static_cast<Board::Resource>(resource)));
        result.push_back(item);
    }
    return result;
}

QVariantList GameBridge::affordableBuilds() const
{
    QVariantList result{false};
    for (int type = static_cast<int>(Board::BuildingType::VILLAGE);
         type <= static_cast<int>(Board::BuildingType::SHIP); ++type) {
        result.push_back(game_ && game_->checkCards(static_cast<Board::BuildingType>(type)));
    }
    return result;
}

QVariantList GameBridge::scores() const
{
    QVariantList result;
    if (!game_) return result;

    const auto points = game_->getVictoryPoints();
    for (int index = 0; index < static_cast<int>(points.size()); ++index) {
        QVariantMap item;
        item.insert(QStringLiteral("player"), index + 1);
        item.insert(QStringLiteral("name"), playerName(index + 1));
        item.insert(QStringLiteral("points"), points[static_cast<size_t>(index)]);
        item.insert(QStringLiteral("active"), index + 1 == active_player_);
        item.insert(QStringLiteral("bot"), index + 1 > player_count_ - bot_count_);
        const auto breakdown = game_->getScoreBreakdown(static_cast<Board::PlayerNum>(index + 1));
        item.insert(QStringLiteral("villages"), breakdown.villages);
        item.insert(QStringLiteral("cities"), breakdown.cities);
        item.insert(QStringLiteral("victoryCards"), breakdown.victoryCards);
        item.insert(QStringLiteral("longestRoute"), breakdown.longestRoute);
        item.insert(QStringLiteral("largestArmy"), breakdown.largestArmy);
        result.push_back(item);
    }
    return result;
}

QVariantList GameBridge::developmentCards() const
{
    QVariantList result;
    if (!game_) return result;

    const auto cards = game_->getPlayerDevCards(currentPlayerId());
    for (int card = 1; card <= 5; ++card) {
        const auto it = cards.find(static_cast<Board::DevelopmentCard>(card));
        const int count = it == cards.end() ? 0 : it->second;
        if (count <= 0) continue;

        QVariantMap item;
        item.insert(QStringLiteral("id"), card);
        item.insert(QStringLiteral("name"), cardName(card));
        item.insert(QStringLiteral("count"), count);
        result.push_back(item);
    }
    return result;
}

QVariantList GameBridge::placementTargets() const
{
    return targets_;
}

QVariantList GameBridge::lastRoll() const
{
    return last_roll_;
}

void GameBridge::startGame(int playerCount, bool balanced, int mapLayout, int botCount, int botDifficulty)
{
    if (mapLayout < 0 || mapLayout > static_cast<int>(Board::MapLayout::HOPE_ISLAND) ||
        mapLayout == static_cast<int>(Board::MapLayout::CUSTOM)) {
        setStatus(QStringLiteral("Неизвестный тип карты."));
        emit stateChanged();
        return;
    }
    startGameInternal(playerCount, balanced, mapLayout, botCount, botDifficulty, nullptr);
}

void GameBridge::startCustomGame(int playerCount, int botCount, int mapIndex, int botDifficulty)
{
    const auto* map = map_editor_.savedMap(mapIndex);
    if (!map) {
        setStatus(QStringLiteral("Сохранённая карта не найдена."));
        emit stateChanged();
        return;
    }
    const Board::CustomMap copy = *map;
    if (!Board::separatedCustomRedNumbers(copy)) {
        setStatus(QStringLiteral("Числа 6 и 8 не должны находиться на соседних клетках."));
        emit stateChanged();
        return;
    }
    startGameInternal(playerCount, false, static_cast<int>(Board::MapLayout::CUSTOM), botCount, botDifficulty, &copy,
                      map_editor_.savedNames().value(mapIndex));
}

void GameBridge::startGameInternal(int playerCount, bool balanced, int mapLayout, int botCount, int botDifficulty,
                                   const Board::CustomMap* customMap, const QString& customName)
{
    if (playerCount < 2 || playerCount > 4) {
        setStatus(QStringLiteral("Можно выбрать от 2 до 4 игроков."));
        return;
    }
    if (botCount < 0 || botCount >= playerCount) {
        setStatus(QStringLiteral("Число ботов должно быть меньше числа игроков."));
        emit stateChanged();
        return;
    }
    if (botDifficulty < 0 || botDifficulty > 2) {
        setStatus(QStringLiteral("Неизвестный уровень сложности ботов."));
        emit stateChanged();
        return;
    }

    ++bot_generation_;
    bot_scheduled_ = false;
    game_.reset();
    random_.reset();
    player_count_ = playerCount;
    bot_count_ = botCount;
    bot_difficulty_ = botDifficulty;
    bot_turn_steps_ = 0;
    bot_traded_ = false;
    bot_played_card_ = false;
    bot_move_checked_ = false;
    bot_blocked_ = false;
    balanced_layout_ = balanced;
    map_layout_ = mapLayout;
    game_appearance_mode_ = appearance_mode_;
    custom_map_name_ = customName;
    legacy_promised_land_ = false;
    legacy_hope_island_ = false;
    active_player_ = 1;
    setup_index_ = 0;
    pending_building_ = static_cast<int>(Board::BuildingType::VILLAGE);
    pending_card_ = 0;
    move_ship_x_ = -1;
    move_ship_y_ = -1;
    gold_resume_player_ = 0;
    gold_resume_phase_.clear();
    gold_resume_status_.clear();
    discard_remaining_.clear();
    discard_resume_player_ = 0;
    victim_pirate_ = false;
    bot_setup_village_ = {-1, -1};
    setup_order_.clear();
    last_roll_.clear();
    for (int player = 1; player <= player_count_; ++player) setup_order_.push_back(player);
    for (int player = player_count_; player >= 1; --player) setup_order_.push_back(player);

    game_seed_ = static_cast<unsigned int>(QDateTime::currentMSecsSinceEpoch());
    custom_map_ = customMap ? *customMap : Board::CustomMap{};
    random_ = std::make_unique<utility::Random>(game_seed_);
    game_ = std::make_unique<Board::Catan>(*random_, player_count_, balanced,
                                           static_cast<Board::MapLayout>(mapLayout),
                                           customMap ? &custom_map_ : nullptr);
    emit gameAppearanceChanged();
    game_->changeCurPlayer(currentPlayerId());
    phase_ = QStringLiteral("setupVillage");
    setStatus(QStringLiteral("%1: выберите первое поселение на поле.").arg(playerName(1)));
    refreshTargets();
    saveGame();
    emit stateChanged();
}

void GameBridge::rollDice()
{
    if (!game_ || phase_ != QStringLiteral("roll")) return;

    const int first = random_->getRandomNumberFromTo(1, 6);
    const int second = random_->getRandomNumberFromTo(1, 6);
    const int total = first + second;
    last_roll_ = QVariantList{first, second};

    if (total == 7) {
        phase_ = game_->hasSea() ? QStringLiteral("chooseRaider") : QStringLiteral("robber");
        pending_card_ = 0;
        setStatus(game_->hasSea()
            ? QStringLiteral("Выпало 7: нажмите на фигурку разбойника или пирата.")
            : QStringLiteral("Выпало 7: выберите гекс, куда переместить разбойника."));
        discard_remaining_.assign(static_cast<size_t>(player_count_ + 1), 0);
        discard_resume_player_ = active_player_;
        for (int player = 1; player <= player_count_; ++player) {
            int totalCards = 0;
            for (int resource = 1; resource <= Board::TERRITORIESNUM; ++resource)
                totalCards += game_->getPlayerResNum(static_cast<Board::PlayerNum>(player),
                                                     static_cast<Board::Resource>(resource));
            if (totalCards > 7) discard_remaining_[static_cast<size_t>(player)] = totalCards / 2;
        }
        for (int player = 1; player <= player_count_; ++player) {
            if (!discard_remaining_[static_cast<size_t>(player)]) continue;
            active_player_ = player;
            game_->changeCurPlayer(currentPlayerId());
            phase_ = QStringLiteral("discard");
            setStatus(QStringLiteral("%1: сбросьте половину ресурсов.").arg(playerName(player)));
            break;
        }
    } else {
        game_->giveResources(total);
        phase_ = QStringLiteral("actions");
        setStatus(QStringLiteral("Выпало %1. Полученные ресурсы добавлены; можно строить или обмениваться.").arg(total));
    }
    pending_building_ = 0;
    beginGoldSelection();
    refreshTargets();
    emit stateChanged();
}

void GameBridge::selectBuild(int buildingType)
{
    if (!game_ || (phase_ != QStringLiteral("actions") && phase_ != QStringLiteral("freeRoutes"))) return;
    if (buildingType != static_cast<int>(Board::BuildingType::ROAD) &&
        buildingType != static_cast<int>(Board::BuildingType::SHIP) &&
        buildingType != static_cast<int>(Board::BuildingType::VILLAGE) &&
        buildingType != static_cast<int>(Board::BuildingType::CITY)) return;
    if (phase_ == QStringLiteral("freeRoutes") &&
        buildingType != static_cast<int>(Board::BuildingType::ROAD) &&
        buildingType != static_cast<int>(Board::BuildingType::SHIP)) return;

    pending_building_ = buildingType;
    refreshTargets();
    if (targets_.isEmpty()) {
        setStatus(QStringLiteral("Нет доступных мест или ресурсов для этого строительства."));
        emit stateChanged();
        return;
    }

    const QString name = buildingType == static_cast<int>(Board::BuildingType::SHIP)
        ? QStringLiteral("корабль")
        : buildingType == static_cast<int>(Board::BuildingType::ROAD)
        ? QStringLiteral("дорогу")
        : (buildingType == static_cast<int>(Board::BuildingType::CITY)
               ? QStringLiteral("город")
               : QStringLiteral("поселение"));
    setStatus(QStringLiteral("Выбрано строительство: %1. Нажмите подсвеченное место на поле.").arg(name));
    emit stateChanged();
}

void GameBridge::buyDevelopmentCard()
{
    if (!game_ || phase_ != QStringLiteral("actions")) return;
    game_->changeCurPlayer(currentPlayerId());
    const auto card = game_->buildDevCard();
    if (card == Board::DevelopmentCard::NONE) {
        setStatus(QStringLiteral("Недостаточно ресурсов для покупки карты развития."));
        emit stateChanged();
        return;
    }
    finishAction(QStringLiteral("%1 купил карту «%2».").arg(playerName(active_player_), cardName(static_cast<int>(card))));
}

void GameBridge::playDevelopmentCard(int cardType, int extraData)
{
    if (!game_ || phase_ != QStringLiteral("actions")) return;
    if (cardType < 1 || cardType > 5) return;

    const auto cards = game_->getPlayerDevCards(currentPlayerId());
    const auto it = cards.find(static_cast<Board::DevelopmentCard>(cardType));
    if (it == cards.end() || it->second <= 0) {
        setStatus(QStringLiteral("У игрока нет такой карты."));
        emit stateChanged();
        return;
    }

    if (cardType == static_cast<int>(Board::DevelopmentCard::KNIGHT) &&
        (extraData < 0 || extraData >= game_->getHexCount())) {
        pending_card_ = cardType;
        phase_ = game_->hasSea() ? QStringLiteral("devChooseRaider") : QStringLiteral("devRobber");
        setStatus(game_->hasSea()
            ? QStringLiteral("Карта «Рыцарь»: нажмите на разбойника или пирата на карте.")
            : QStringLiteral("Карта «Рыцарь»: выберите гекс для разбойника."));
        refreshTargets();
        emit stateChanged();
        return;
    }

    if (cardType == static_cast<int>(Board::DevelopmentCard::MONOPOLY) &&
        (extraData < 1 || extraData > Board::TERRITORIESNUM)) {
        setStatus(QStringLiteral("Для «Монополии» выберите ресурс от 1 до 5."));
        emit stateChanged();
        return;
    }

    game_->changeCurPlayer(currentPlayerId());
    game_->playDevCard(static_cast<Board::DevelopmentCard>(cardType), extraData);
    if (game_->freeRoutesRemaining() > 0) {
        phase_ = QStringLiteral("freeRoutes");
        pending_building_ = 0;
        setStatus(QStringLiteral("Постройте до двух дорог или кораблей бесплатно."));
        refreshTargets();
        emit stateChanged();
        return;
    }
    finishAction(QStringLiteral("%1 разыграл карту «%2».").arg(playerName(active_player_), cardName(cardType)));
}

void GameBridge::trade(int ownedResource, int requiredResource)
{
    if (!game_ || phase_ != QStringLiteral("actions")) return;
    if (ownedResource < 1 || ownedResource > Board::TERRITORIESNUM ||
        requiredResource < 1 || requiredResource > Board::TERRITORIESNUM ||
        ownedResource == requiredResource) {
        setStatus(QStringLiteral("Выберите два разных ресурса для обмена."));
        emit stateChanged();
        return;
    }

    game_->changeCurPlayer(currentPlayerId());
    const int rate = game_->tradeRate(currentPlayerId(), static_cast<Board::Resource>(ownedResource));
    const bool success = game_->trade(static_cast<Board::Resource>(ownedResource),
                                      static_cast<Board::Resource>(requiredResource));
    if (success) {
        finishAction(QStringLiteral("Обмен выполнен: %1 ресурса «%2» на 1 «%3».")
                         .arg(rate).arg(resourceName(ownedResource), resourceName(requiredResource)));
    } else {
        setStatus(QStringLiteral("Для обмена нужно не менее %1 единиц выбранного ресурса.").arg(rate));
        emit stateChanged();
    }
}

QVariantMap GameBridge::tradeOptions(const QVariantList& values) const
{
    QVariantMap result{{QStringLiteral("valid"), false}};
    if (!game_ || leaving_game_ || botTurn() || phase_ != QStringLiteral("actions")) {
        result.insert(QStringLiteral("error"), QStringLiteral("Торговля доступна в свой ход после броска."));
        return result;
    }
    Board::TradeAmounts amounts{};
    if (!readTradeAmounts(values, amounts) || !game_->canOfferTrade(amounts)) {
        result.insert(QStringLiteral("error"),
                      QStringLiteral("Выберите, что отдать (−) и получить (+), не превышая свой запас."));
        return result;
    }
    QVariantList partners;
    int agreeingBots = 0;
    for (int player = 1; player <= player_count_; ++player) {
        if (player == active_player_) continue;
        const auto id = static_cast<Board::PlayerNum>(player);
        const bool bot = player > player_count_ - bot_count_;
        bool accepts = game_->canTrade(amounts, id);
        if (bot && accepts) {
            qint64 before = 0;
            qint64 after = 0;
            qint64 given = 0;
            qint64 received = 0;
            for (int i = 0; i < Board::TERRITORIESNUM; ++i) {
                const int count = game_->getPlayerResNum(id, static_cast<Board::Resource>(i + 1));
                before += resourceUtility(count);
                after += resourceUtility(static_cast<qint64>(count) - amounts[i]);
                given += qMax(amounts[i], 0);
                received -= qMin(amounts[i], 0);
            }
            accepts = received >= given && after >= before;
        }
        if (bot && !accepts) continue;
        if (bot) ++agreeingBots;
        partners.push_back(QVariantMap{
            {QStringLiteral("player"), player}, {QStringLiteral("bot"), bot},
            {QStringLiteral("accepts"), accepts}});
    }
    bool harbor = false;
    for (int i = 0; i < Board::TERRITORIESNUM; ++i)
        if (amounts[i] < 0 &&
            game_->tradeRate(currentPlayerId(), static_cast<Board::Resource>(i + 1)) < 4)
            harbor = true;
    result.insert(QStringLiteral("valid"), true);
    result.insert(QStringLiteral("players"), partners);
    result.insert(QStringLiteral("agreeingBots"), agreeingBots);
    result.insert(QStringLiteral("bankAllowed"), game_->canTrade(amounts));
    result.insert(QStringLiteral("bankText"), !harbor ? QStringLiteral("Обменять через банк (4:1)") :
                  gameAppearanceMode() == 2 ? QStringLiteral("Отправить караван") :
                  gameAppearanceMode() == 1 ? QStringLiteral("Поменять у местных") :
                                          QStringLiteral("Торговля в гавани"));
    result.insert(QStringLiteral("bankHint"), game_->canTrade(amounts)
        ? QStringLiteral("Обменять весь выбранный набор ресурсов.")
        : QStringLiteral("Отдавайте каждый ресурс кратно его курсу; сумма получаемого должна совпадать."));
    return result;
}

bool GameBridge::exchange(const QVariantList& values, int partner, int expectedPlayer)
{
    const auto fail = [this](const QString& message) {
        setStatus(message);
        emit stateChanged();
        return false;
    };
    if (expectedPlayer != active_player_)
        return fail(QStringLiteral("Ход сменился. Составьте предложение заново."));
    const auto options = tradeOptions(values);
    if (!options.value(QStringLiteral("valid")).toBool())
        return fail(options.value(QStringLiteral("error")).toString());
    bool allowed = partner == 0 && options.value(QStringLiteral("bankAllowed")).toBool();
    for (const auto& entry : options.value(QStringLiteral("players")).toList()) {
        const auto player = entry.toMap();
        if (player.value(QStringLiteral("player")).toInt() == partner)
            allowed = player.value(QStringLiteral("accepts")).toBool();
    }
    Board::TradeAmounts amounts{};
    if (!allowed || !readTradeAmounts(values, amounts) ||
        !game_->trade(amounts, static_cast<Board::PlayerNum>(partner)))
        return fail(QStringLiteral("Обмен недоступен. Проверьте ресурсы, согласие партнёра и курс банка."));
    finishAction(partner == 0 ? QStringLiteral("Обмен с банком выполнен.") :
        QStringLiteral("Обмен выполнен. Партнёр: %1.").arg(playerName(partner)));
    return true;
}

void GameBridge::endTurn()
{
    if (!game_ || leaving_game_ || phase_ != QStringLiteral("actions")) return;

    if (game_->isFinished()) {
        phase_ = QStringLiteral("finished");
        setStatus(QStringLiteral("Победитель: %1!").arg(playerName(active_player_)));
        refreshTargets();
        saveGame();
        emit stateChanged();
        return;
    }

    active_player_ = active_player_ % player_count_ + 1;
    game_->changeCurPlayer(currentPlayerId());
    game_->startTurn();
    bot_turn_steps_ = 0;
    bot_traded_ = false;
    bot_played_card_ = false;
    bot_move_checked_ = false;
    pending_building_ = 0;
    phase_ = QStringLiteral("roll");
    setStatus(QStringLiteral("Ход: %1. Бросаем кубики.").arg(playerName(active_player_)));
    refreshTargets();
    saveGame();
    emit stateChanged();
}

void GameBridge::chooseRaider(bool pirate)
{
    if (!game_ || !game_->hasSea() ||
        (phase_ != QStringLiteral("chooseRaider") && phase_ != QStringLiteral("devChooseRaider"))) return;
    if (pirate && game_->getPirateIndex() < 0) {
        bool available = false;
        for (int i = 0; i < game_->getHexCount(); ++i)
            if (!game_->isFog(i) && Board::isWater(game_->getHex(i)->getResource()))
                available = true;
        if (!available) {
            setStatus(QStringLiteral("Нет открытых морских клеток для пирата. Выберите разбойника."));
            emit stateChanged();
            return;
        }
    }
    const bool knight = phase_ == QStringLiteral("devChooseRaider");
    phase_ = pirate ? (knight ? QStringLiteral("devPirate") : QStringLiteral("pirate"))
                    : (knight ? QStringLiteral("devRobber") : QStringLiteral("robber"));
    setStatus(pirate ? QStringLiteral("Выберите морскую клетку для пирата.")
                     : QStringLiteral("Выберите сухопутную клетку для разбойника."));
    emit stateChanged();
}

void GameBridge::choosePirateFrame()
{
    if (!game_ || (phase_ != QStringLiteral("pirate") && phase_ != QStringLiteral("devPirate"))) return;
    const bool knight = phase_ == QStringLiteral("devPirate");
    if (!(knight ? game_->playKnightPirate(-1) : game_->movePirate(-1))) return;
    pending_card_ = 0;
    finishRaiderMove(true);
}

void GameBridge::chooseSetupRoute(bool ship)
{
    if (!game_ || !game_->hasSea() || phase_ != QStringLiteral("setupRoad")) return;
    pending_building_ = static_cast<int>(ship ? Board::BuildingType::SHIP : Board::BuildingType::ROAD);
    refreshTargets();
    setStatus(ship ? QStringLiteral("Выберите место для корабля у последнего поселения.")
                   : QStringLiteral("Выберите место для дороги у последнего поселения."));
    emit stateChanged();
}

void GameBridge::selectShipMove()
{
    if (!game_ || !game_->hasSea() || phase_ != QStringLiteral("actions")) return;
    pending_building_ = static_cast<int>(Board::BuildingType::SHIP);
    phase_ = QStringLiteral("moveShipFrom");
    refreshTargets();
    if (targets_.isEmpty()) {
        phase_ = QStringLiteral("actions");
        pending_building_ = 0;
        setStatus(QStringLiteral("Нет корабля, доступного для перемещения."));
    } else setStatus(QStringLiteral("Выберите открытый корабль для перемещения."));
    emit stateChanged();
}

void GameBridge::cancelShipMove()
{
    if (phase_ != QStringLiteral("moveShipFrom") && phase_ != QStringLiteral("moveShipTo")) return;
    phase_ = QStringLiteral("actions");
    pending_building_ = 0;
    setStatus(QStringLiteral("Перемещение корабля отменено."));
    refreshTargets();
    emit stateChanged();
}

void GameBridge::beginGoldSelection()
{
    if (!game_) return;
    for (int player = 1; player <= player_count_; ++player) {
        if (game_->getPendingGold(static_cast<Board::PlayerNum>(player)) <= 0) continue;
        gold_resume_player_ = active_player_;
        gold_resume_phase_ = phase_;
        gold_resume_status_ = status_;
        active_player_ = player;
        game_->changeCurPlayer(currentPlayerId());
        phase_ = QStringLiteral("gold");
        setStatus(QStringLiteral("%1: выберите ресурс за золотое поле.").arg(playerName(player)));
        return;
    }
}

void GameBridge::chooseGold(int resource)
{
    if (!game_ || phase_ != QStringLiteral("gold") ||
        !game_->chooseGoldResource(currentPlayerId(), static_cast<Board::Resource>(resource))) return;
    for (int player = 1; player <= player_count_; ++player) {
        if (game_->getPendingGold(static_cast<Board::PlayerNum>(player)) <= 0) continue;
        active_player_ = player;
        game_->changeCurPlayer(currentPlayerId());
        setStatus(QStringLiteral("%1: выберите ресурс за золотое поле.").arg(playerName(player)));
        emit stateChanged();
        return;
    }
    active_player_ = gold_resume_player_;
    game_->changeCurPlayer(currentPlayerId());
    phase_ = gold_resume_phase_;
    setStatus(gold_resume_status_);
    refreshTargets();
    emit stateChanged();
}

void GameBridge::discard(int resource)
{
    if (!game_ || phase_ != QStringLiteral("discard")) return;
    if (!game_->discardResource(currentPlayerId(), static_cast<Board::Resource>(resource))) {
        setStatus(QStringLiteral("Нет выбранного ресурса для сброса."));
        emit stateChanged();
        return;
    }
    --discard_remaining_[static_cast<size_t>(active_player_)];
    for (int player = 1; player <= player_count_; ++player) {
        if (!discard_remaining_[static_cast<size_t>(player)]) continue;
        active_player_ = player;
        game_->changeCurPlayer(currentPlayerId());
        setStatus(QStringLiteral("%1: сбросьте половину ресурсов.").arg(playerName(player)));
        emit stateChanged();
        return;
    }
    active_player_ = discard_resume_player_;
    game_->changeCurPlayer(currentPlayerId());
    phase_ = game_->hasSea() ? QStringLiteral("chooseRaider") : QStringLiteral("robber");
    setStatus(game_->hasSea() ? QStringLiteral("Нажмите на разбойника или пирата на карте.")
                              : QStringLiteral("Выберите клетку для разбойника."));
    emit stateChanged();
}

void GameBridge::finishFreeRoutes()
{
    if (!game_ || phase_ != QStringLiteral("freeRoutes")) return;
    game_->finishFreeRoutes();
    finishAction(QStringLiteral("Бесплатное строительство завершено."));
}

void GameBridge::finishRaiderMove(bool pirate)
{
    victim_pirate_ = pirate;
    if (game_->raiderVictims(pirate).empty()) {
        finishAction(pirate ? QStringLiteral("Пират перемещён.")
                            : QStringLiteral("Разбойник перемещён."));
        return;
    }
    phase_ = QStringLiteral("chooseVictim");
    pending_building_ = 0;
    setStatus(QStringLiteral("Выберите игрока, у которого украсть случайный ресурс."));
    refreshTargets();
    emit stateChanged();
}

void GameBridge::chooseVictim(int player)
{
    if (!game_ || phase_ != QStringLiteral("chooseVictim")) return;
    const auto resource = game_->stealFrom(static_cast<Board::PlayerNum>(player), victim_pirate_);
    if (resource == Board::Resource::NONE) return;
    finishAction(QStringLiteral("Украден ресурс «%1».").arg(resourceName(static_cast<int>(resource))));
}

void GameBridge::returnToMenu()
{
    if (!game_ || leaving_game_) return;
    leaving_game_ = true;
    ++bot_generation_;
    bot_scheduled_ = false;
    if (!saveGame()) {
        leaving_game_ = false;
        emit saveStateChanged();
        emit stateChanged();
        return;
    }
    setStatus(QStringLiteral("Сохраняем партию…"));
    emit saveStateChanged();
    emit stateChanged();
}

void GameBridge::finishReturnToMenu()
{
    leaving_game_ = false;
    ++bot_generation_;
    bot_scheduled_ = false;
    game_.reset();
    random_.reset();
    emit gameAppearanceChanged();
    targets_.clear();
    phase_ = QStringLiteral("menu");
    setStatus({});
    emit stateChanged();
}

bool GameBridge::saveGame()
{
    if (!game_) return false;
    std::ostringstream model;
    game_->save(model);
    random_->save(model);
    if (!model) {
        setStatus(QStringLiteral("Не удалось подготовить сохранение."));
        emit stateChanged();
        return false;
    }

    QList<int> setupOrder;
    for (int player : setup_order_) setupOrder.append(player);
    QList<int> discards;
    for (int amount : discard_remaining_) discards.append(amount);
    QByteArray payload;
    QDataStream stream(&payload, QIODevice::WriteOnly);
    stream.setVersion(QDataStream::Qt_5_6);
    stream << quint32(6) << quint32(game_seed_) << qint32(player_count_) << qint32(active_player_)
           << qint32(setup_index_) << qint32(pending_building_) << qint32(pending_card_)
           << balanced_layout_ << qint32(map_layout_) << qint32(move_ship_x_) << qint32(move_ship_y_)
           << qint32(gold_resume_player_) << gold_resume_phase_ << gold_resume_status_
           << discards << qint32(discard_resume_player_) << victim_pirate_
           << qint32(bot_count_) << qint32(bot_turn_steps_) << bot_traded_ << bot_played_card_
           << bot_blocked_ << qint32(bot_setup_village_.first) << qint32(bot_setup_village_.second)
           << setupOrder << phase_ << status_ << last_roll_ << QByteArray::fromStdString(model.str())
           << (map_layout_ == static_cast<int>(Board::MapLayout::CUSTOM) ? MapEditor::encodeMap(custom_map_) : QByteArray())
           << qint32(game_appearance_mode_) << custom_map_name_ << legacy_promised_land_ << legacy_hope_island_
           << qint32(bot_difficulty_);
    if (stream.status() != QDataStream::Ok) {
        setStatus(QStringLiteral("Не удалось подготовить сохранение."));
        emit stateChanged();
        return false;
    }
    pending_save_ = payload;
    startPendingSave();
    return true;
}

void GameBridge::startPendingSave()
{
    if (save_in_progress_ || pending_save_.isEmpty()) return;
    const QByteArray payload = pending_save_;
    pending_save_.clear();
    save_in_progress_ = true;
    save_watcher_.setFuture(QtConcurrent::run(writeSave, savePath(), payload));
    emit saveStateChanged();
}

bool GameBridge::loadGame()
{
    if (saving() || leaving_game_) {
        setStatus(QStringLiteral("Дождитесь окончания сохранения."));
        emit stateChanged();
        return false;
    }
    QFile file(savePath());
    const auto fail = [this](const QString& message) {
        setStatus(message);
        emit stateChanged();
        return false;
    };
    if (!file.open(QIODevice::ReadOnly))
        return fail(QStringLiteral("Не удалось открыть сохранение: %1").arg(file.errorString()));
    if (file.size() < 42 || file.size() > 1024 * 1024)
        return fail(QStringLiteral("Сохранение повреждено или имеет неизвестный формат."));
    const QByteArray data = file.readAll();
    if (file.error() != QFile::NoError || data.left(10) != QByteArray("CATANSAVE1", 10) ||
        QCryptographicHash::hash(data.mid(42), QCryptographicHash::Sha256) != data.mid(10, 32))
        return fail(QStringLiteral("Сохранение повреждено или имеет неизвестный формат."));

    QDataStream stream(data.mid(42));
    stream.setVersion(QDataStream::Qt_5_6);
    quint32 version, seed;
    qint32 players, active, setupIndex, building, card, layout, moveX, moveY, goldPlayer;
    qint32 discardPlayer, bots, botSteps, botVillageX, botVillageY;
    qint32 savedAppearance = appearance_mode_;
    qint32 difficulty = 1;
    bool balanced, victimPirate, traded, playedCard, blocked;
    QString goldPhase, goldStatus, phase, status;
    QList<int> discards, setupOrder;
    QVariantList roll;
    QByteArray model, customData;
    QString customName;
    bool legacyPromisedLand = true;
    bool legacyHopeIsland = true;
    stream >> version >> seed >> players >> active >> setupIndex >> building >> card >> balanced >> layout
           >> moveX >> moveY >> goldPlayer >> goldPhase >> goldStatus >> discards >> discardPlayer
           >> victimPirate >> bots >> botSteps >> traded >> playedCard >> blocked
           >> botVillageX >> botVillageY >> setupOrder >> phase >> status >> roll >> model;
    if (version >= 3 && version <= 6) stream >> customData;
    if (version >= 4 && version <= 6) stream >> savedAppearance;
    if (version >= 5 && version <= 6) stream >> customName >> legacyPromisedLand >> legacyHopeIsland;
    if (version == 6) stream >> difficulty;
    const QSet<QString> phases{QStringLiteral("setupVillage"), QStringLiteral("setupRoad"),
        QStringLiteral("roll"), QStringLiteral("actions"), QStringLiteral("freeRoutes"),
        QStringLiteral("moveShipFrom"), QStringLiteral("moveShipTo"), QStringLiteral("gold"),
        QStringLiteral("discard"), QStringLiteral("chooseRaider"), QStringLiteral("devChooseRaider"),
        QStringLiteral("robber"), QStringLiteral("devRobber"), QStringLiteral("pirate"),
        QStringLiteral("devPirate"), QStringLiteral("chooseVictim"), QStringLiteral("finished")};
    if (stream.status() != QDataStream::Ok || !stream.atEnd() || (version < 2 || version > 6) ||
        difficulty < 0 || difficulty > 2 ||
        customName.size() > 512 ||
        savedAppearance < 0 || savedAppearance > 2 ||
        players < 2 || players > 4 || active < 1 || active > players || layout < 0 ||
        layout > static_cast<int>(Board::MapLayout::HOPE_ISLAND) ||
        (version == 2 && layout == 6) ||
        bots < 0 || bots >= players || setupIndex < 0 || setupIndex > players * 2 ||
        setupOrder.size() != players * 2 || building < 0 || building > 5 || card < 0 || card > 5 ||
        goldPlayer < 0 || goldPlayer > players || discardPlayer < 0 || discardPlayer > players ||
        discards.size() > players + 1 || botSteps < 0 || botSteps > 10000 ||
        !phases.contains(phase) || (roll.size() != 0 && roll.size() != 2))
        return fail(QStringLiteral("Сохранение содержит некорректное состояние игры."));
    for (int player : setupOrder)
        if (player < 1 || player > players)
            return fail(QStringLiteral("Сохранение содержит некорректный порядок игроков."));
    for (int amount : discards)
        if (amount < 0 || amount > 10000)
            return fail(QStringLiteral("Сохранение содержит некорректный сброс ресурсов."));
    for (const QVariant& die : roll)
        if (die.toInt() < 1 || die.toInt() > 6)
            return fail(QStringLiteral("Сохранение содержит некорректный бросок кубиков."));

    Board::CustomMap customMap;
    if (layout == static_cast<int>(Board::MapLayout::CUSTOM) && !MapEditor::decodeMap(customData, customMap))
        return fail(QStringLiteral("Не удалось восстановить собственную карту."));
    auto newRandom = std::make_unique<utility::Random>(seed);
    auto newGame = std::make_unique<Board::Catan>(*newRandom, players, balanced,
                                                   static_cast<Board::MapLayout>(layout),
                                                   layout == static_cast<int>(Board::MapLayout::CUSTOM) ? &customMap : nullptr,
                                                   legacyPromisedLand, legacyHopeIsland);
    std::istringstream modelStream(model.toStdString());
    if (!newGame->load(modelStream) || !newRandom->load(modelStream))
        return fail(QStringLiteral("Не удалось восстановить игровое поле."));

    ++bot_generation_;
    bot_scheduled_ = false;
    game_.reset();
    random_.reset();
    random_ = std::move(newRandom);
    game_ = std::move(newGame);
    player_count_ = players;
    active_player_ = active;
    setup_index_ = setupIndex;
    pending_building_ = building;
    pending_card_ = card;
    balanced_layout_ = balanced;
    map_layout_ = layout;
    game_appearance_mode_ = savedAppearance;
    custom_map_name_ = customName;
    legacy_promised_land_ = legacyPromisedLand;
    legacy_hope_island_ = legacyHopeIsland;
    emit gameAppearanceChanged();
    custom_map_ = std::move(customMap);
    game_seed_ = seed;
    move_ship_x_ = moveX;
    move_ship_y_ = moveY;
    gold_resume_player_ = goldPlayer;
    gold_resume_phase_ = goldPhase;
    gold_resume_status_ = goldStatus;
    discard_remaining_.assign(discards.begin(), discards.end());
    discard_resume_player_ = discardPlayer;
    victim_pirate_ = victimPirate;
    bot_count_ = bots;
    bot_difficulty_ = difficulty;
    bot_turn_steps_ = botSteps;
    bot_traded_ = traded;
    bot_played_card_ = playedCard;
    bot_move_checked_ = false;
    bot_blocked_ = blocked;
    bot_setup_village_ = {botVillageX, botVillageY};
    setup_order_.assign(setupOrder.begin(), setupOrder.end());
    phase_ = phase;
    status_ = status;
    last_roll_ = roll;
    refreshTargets();
    emit stateChanged();
    return true;
}

void GameBridge::takeControl()
{
    if (!botTurn()) return;
    bot_count_ = 0;
    bot_blocked_ = false;
    setStatus(QStringLiteral("Управление передано: %1.").arg(playerName(active_player_)));
    emit stateChanged();
}

void GameBridge::scheduleBot()
{
    if (leaving_game_ || !botTurn() || bot_scheduled_ || bot_blocked_) return;
    bot_scheduled_ = true;
    const quint64 generation = bot_generation_;
    QTimer::singleShot(350, this, [this, generation]() {
        if (generation != bot_generation_) return;
        bot_scheduled_ = false;
        if (botTurn() && !bot_blocked_) runBotStep();
    });
}

int GameBridge::botVillageScore(int x, int y) const
{
    const int weights[] = {0, 0, 1, 2, 3, 4, 5, 0, 5, 4, 3, 2, 1};
    bool resources[Board::TERRITORIESNUM + 1] = {};
    bool existing[Board::TERRITORIESNUM + 1] = {};
    int score = 0;
    for (int i = 0; i < game_->getHexCount(); ++i) {
        const auto& hex = game_->getHex(i);
        if (game_->isFog(i)) continue;
        const auto resource = hex->getResource();
        if (Board::isWater(resource) || resource == Board::Resource::NONE) continue;
        bool adjacent = false;
        for (int c = 0; c < Board::HEXVERTNUM; ++c) {
            const auto vertex = hex->getVertex(c);
            if (vertex == std::make_pair(x, y)) adjacent = true;
            if (resource >= Board::Resource::WOOL && resource <= Board::Resource::WHEAT &&
                game_->getFieldCell(vertex.first, vertex.second)->getPlayer() == currentPlayerId())
                existing[static_cast<int>(resource)] = true;
        }
        if (!adjacent) continue;
        const int number = hex->getNum();
        if (number >= 2 && number <= 12)
            score += weights[number] * (resource == Board::Resource::GOLD ? 4 : 3);
        if (resource >= Board::Resource::WOOL && resource <= Board::Resource::WHEAT)
            resources[static_cast<int>(resource)] = true;
    }
    for (int r = 1; r <= Board::TERRITORIESNUM; ++r)
        if (resources[r]) score += 4 + (bot_difficulty_ == 2 && !existing[r] ? 8 : 0);
    for (const auto& harbor : game_->getHarbors())
        if (game_->isHarborVisible(harbor))
        if (harbor.first == std::make_pair(x, y) || harbor.second == std::make_pair(x, y)) score += 5;
    return score;
}

int GameBridge::botResourceNeed(int resource) const
{
    std::array<int, Board::TERRITORIESNUM> hand{};
    for (int r = 1; r <= Board::TERRITORIESNUM; ++r)
        hand[static_cast<size_t>(r - 1)] = game_->getPlayerResNum(currentPlayerId(), static_cast<Board::Resource>(r));
    const int before = botHandValue(hand, game_->hasSea());
    ++hand[static_cast<size_t>(resource - 1)];
    return botHandValue(hand, game_->hasSea()) - before;
}

int GameBridge::botRouteScore(int x, int y) const
{
    const auto& route = game_->getFieldCell(x, y);
    int best = 0;
    for (int i = 0; i < 2; ++i) {
        const auto vertex = route->getVertex(i);
        const auto& node = game_->getFieldCell(vertex.first, vertex.second);
        if (node->getPlayer() != Board::PlayerNum::NONE) continue;
        bool open = true;
        for (size_t j = 0; j < node->getVertexNum(); ++j) {
            const auto neighbor = node->getVertex(static_cast<int>(j));
            if (game_->getFieldCell(neighbor.first, neighbor.second)->getPlayer() != Board::PlayerNum::NONE)
                open = false;
        }
        if (open) best = std::max(best, botVillageScore(vertex.first, vertex.second));
        if (bot_difficulty_ != 2) continue;
        for (size_t j = 0; j < node->getVertexNum(); ++j) {
            const auto neighbor = node->getVertex(static_cast<int>(j));
            const auto& next = game_->getFieldCell(neighbor.first, neighbor.second);
            if (!next || next->getPlayer() != Board::PlayerNum::NONE) continue;
            bool nextOpen = true;
            for (size_t k = 0; k < next->getVertexNum(); ++k) {
                const auto near = next->getVertex(static_cast<int>(k));
                if (game_->getFieldCell(near.first, near.second)->getPlayer() != Board::PlayerNum::NONE)
                    nextOpen = false;
            }
            if (nextOpen) best = std::max(best, botVillageScore(neighbor.first, neighbor.second) * 2 / 3);
        }
        for (int h = 0; h < game_->getHexCount(); ++h) {
            if (!game_->isFog(h)) continue;
            const auto& hex = game_->getHex(h);
            for (int c = 0; c < Board::HEXVERTNUM; ++c)
                if (hex->getVertex(c) == vertex) best = std::max(best, 12);
        }
    }
    return best;
}

int GameBridge::botRaiderScore(int index, bool pirate) const
{
    const auto& hex = game_->getHex(index);
    const int weights[] = {0, 0, 1, 2, 3, 4, 5, 0, 5, 4, 3, 2, 1};
    int score = 0;
    QSet<QString> countedRoutes;
    const auto points = game_->getVictoryPoints();
    for (int v = 0; v < Board::HEXVERTNUM; ++v) {
        const auto vertex = hex->getVertex(v);
        const auto& node = game_->getFieldCell(vertex.first, vertex.second);
        if (!pirate) {
            const auto owner = node->getPlayer();
            if (owner == Board::PlayerNum::NONE) continue;
            const int sign = owner == currentPlayerId() ? -1 : 1;
            const int number = hex->getNum();
            const int production = number >= 2 && number <= 12 ? weights[number] : 0;
            const int threat = sign > 0 ? points[static_cast<size_t>(static_cast<int>(owner) - 1)] : 0;
            score += sign * (6 + production * (node->getType() == Board::BuildingType::CITY ? 2 : 1) + threat);
        } else {
            for (size_t r = 0; r < node->getRoadsNum(); ++r) {
                const auto edge = node->getRoad(static_cast<int>(r));
                const auto& route = game_->getFieldCell(edge.first, edge.second);
                if (!route || route->getType() != Board::BuildingType::SHIP ||
                    route->getPlayer() == Board::PlayerNum::NONE) continue;
                bool bothOnHex = true;
                for (int endpoint = 0; endpoint < 2; ++endpoint) {
                    bool found = false;
                    for (int corner = 0; corner < Board::HEXVERTNUM; ++corner)
                        found = found || route->getVertex(endpoint) == hex->getVertex(corner);
                    bothOnHex = bothOnHex && found;
                }
                const auto key = pointKey(edge.first, edge.second);
                if (!bothOnHex || countedRoutes.contains(key)) continue;
                countedRoutes.insert(key);
                score += route->getPlayer() == currentPlayerId() ? -8 : 8;
            }
        }
    }
    return score;
}

std::pair<int, int> GameBridge::botBestTarget() const
{
    std::pair<int, int> best = {-1, -1};
    int bestScore = std::numeric_limits<int>::min();
    int eligible = 0;
    const bool route = pending_building_ == static_cast<int>(Board::BuildingType::ROAD) ||
                       pending_building_ == static_cast<int>(Board::BuildingType::SHIP);
    for (const auto& value : targets_) {
        const auto target = value.toMap();
        const int x = target.value(QStringLiteral("x")).toInt();
        const int y = target.value(QStringLiteral("y")).toInt();
        const auto& cell = game_->getFieldCell(x, y);
        if (route && phase_ == QStringLiteral("setupRoad") &&
            cell->getVertex(0) != bot_setup_village_ &&
            cell->getVertex(1) != bot_setup_village_) continue;
        if (bot_difficulty_ == 0) {
            if (random_->getRandomNumberFromTo(1, ++eligible) == 1) best = {x, y};
            continue;
        }
        const int score = route ? botRouteScore(x, y) : botVillageScore(x, y);
        if (score > bestScore || (score == bestScore && random_->getRandomNumberFromTo(0, 1) == 0)) {
            bestScore = score;
            best = {x, y};
        }
    }
    return best;
}

void GameBridge::runBotStep()
{
    if (!botTurn()) return;
    const auto block = [this]() {
        bot_blocked_ = true;
        setStatus(QStringLiteral("Бот не нашёл допустимого действия. Можно взять управление на себя."));
        emit stateChanged();
    };
    if (phase_ == QStringLiteral("setupVillage") || phase_ == QStringLiteral("setupRoad") ||
        phase_ == QStringLiteral("freeRoutes")) {
        std::pair<int, int> target{-1, -1};
        if (phase_ == QStringLiteral("setupRoad") && game_->hasSea()) {
            chooseSetupRoute(false);
            target = botBestTarget();
            if (target.first < 0 || bot_difficulty_ == 2) {
                const auto road = target;
                const int roadScore = road.first < 0 ? -1 : botRouteScore(road.first, road.second);
                chooseSetupRoute(true);
                const auto ship = botBestTarget();
                if (ship.first < 0 || (road.first >= 0 && botRouteScore(ship.first, ship.second) <= roadScore)) {
                    chooseSetupRoute(false);
                    target = road;
                } else target = ship;
            }
        } else if (phase_ == QStringLiteral("freeRoutes") && pending_building_ == 0) {
            selectBuild(static_cast<int>(Board::BuildingType::ROAD));
            target = botBestTarget();
            if (game_->hasSea() && (target.first < 0 || bot_difficulty_ == 2)) {
                const auto road = target;
                const int roadScore = road.first < 0 ? -1 : botRouteScore(road.first, road.second);
                selectBuild(static_cast<int>(Board::BuildingType::SHIP));
                const auto ship = botBestTarget();
                if (ship.first < 0 || (road.first >= 0 && botRouteScore(ship.first, ship.second) <= roadScore)) {
                    selectBuild(static_cast<int>(Board::BuildingType::ROAD));
                    target = road;
                } else target = ship;
            }
            if (target.first < 0) { finishFreeRoutes(); return; }
        }
        if (target.first < 0) target = botBestTarget();
        if (target.first < 0) { block(); return; }
        if (phase_ == QStringLiteral("setupVillage")) bot_setup_village_ = target;
        buildAt(target.first, target.second);
        return;
    }
    if (phase_ == QStringLiteral("roll")) { rollDice(); return; }
    if (phase_ == QStringLiteral("gold") || phase_ == QStringLiteral("discard")) {
        int chosen = 1;
        int value = bot_difficulty_ == 2 ? std::numeric_limits<int>::min() :
                    phase_ == QStringLiteral("gold") ? std::numeric_limits<int>::max() : -1;
        for (int r = 1; r <= Board::TERRITORIESNUM; ++r) {
            const int count = game_->getPlayerResNum(currentPlayerId(), static_cast<Board::Resource>(r));
            if (bot_difficulty_ == 2) {
                if (phase_ == QStringLiteral("gold")) {
                    const int need = botResourceNeed(r);
                    if (need > value) { value = need; chosen = r; }
                } else if (count > 0) {
                    std::array<int, Board::TERRITORIESNUM> hand{};
                    for (int i = 1; i <= Board::TERRITORIESNUM; ++i)
                        hand[static_cast<size_t>(i - 1)] =
                            game_->getPlayerResNum(currentPlayerId(), static_cast<Board::Resource>(i));
                    const int before = botHandValue(hand, game_->hasSea());
                    --hand[static_cast<size_t>(r - 1)];
                    const int retain = botHandValue(hand, game_->hasSea()) - before;
                    if (retain > value) { value = retain; chosen = r; }
                }
                continue;
            }
            if ((phase_ == QStringLiteral("gold") && count < value) ||
                (phase_ == QStringLiteral("discard") && count > value)) {
                value = count;
                chosen = r;
            }
        }
        if (phase_ == QStringLiteral("gold")) chooseGold(chosen);
        else if (game_->getPlayerResNum(currentPlayerId(), static_cast<Board::Resource>(chosen)) > 0) discard(chosen);
        else block();
        return;
    }
    if (phase_ == QStringLiteral("chooseRaider") || phase_ == QStringLiteral("devChooseRaider")) {
        bool pirate = false;
        if (bot_difficulty_ == 2) {
            int landScore = std::numeric_limits<int>::min();
            int seaScore = std::numeric_limits<int>::min();
            for (int i = 0; i < game_->getHexCount(); ++i) {
                if (game_->isFog(i)) continue;
                const bool sea = Board::isWater(game_->getHex(i)->getResource());
                if (i == (sea ? game_->getPirateIndex() : game_->getRobbersIndx())) continue;
                int& score = sea ? seaScore : landScore;
                score = std::max(score, botRaiderScore(i, sea));
            }
            pirate = seaScore > landScore;
        }
        chooseRaider(pirate);
        return;
    }
    if (phase_ == QStringLiteral("robber") || phase_ == QStringLiteral("devRobber") ||
        phase_ == QStringLiteral("pirate") || phase_ == QStringLiteral("devPirate")) {
        const bool pirate = phase_ == QStringLiteral("pirate") || phase_ == QStringLiteral("devPirate");
        int best = -1;
        int bestScore = std::numeric_limits<int>::min();
        for (int i = 0; i < game_->getHexCount(); ++i) {
            const auto& hex = game_->getHex(i);
            if (game_->isFog(i)) continue;
            if (Board::isWater(hex->getResource()) != pirate ||
                i == (pirate ? game_->getPirateIndex() : game_->getRobbersIndx())) continue;
            int score = bot_difficulty_ == 2 ? botRaiderScore(i, pirate) : 0;
            for (int v = 0; bot_difficulty_ != 2 && v < Board::HEXVERTNUM; ++v) {
                const auto vertex = hex->getVertex(v);
                const auto owner = game_->getFieldCell(vertex.first, vertex.second)->getPlayer();
                if (owner == currentPlayerId()) score -= 5;
                else if (owner != Board::PlayerNum::NONE) score += 8;
            }
            if (score > bestScore) { bestScore = score; best = i; }
        }
        if (best < 0) block(); else chooseHex(best);
        return;
    }
    if (phase_ == QStringLiteral("chooseVictim")) {
        const auto victims = game_->raiderVictims(victim_pirate_);
        if (victims.empty()) { block(); return; }
        auto best = victims.front();
        int most = -1;
        for (auto player : victims) {
            int count = 0;
            for (int r = 1; r <= Board::TERRITORIESNUM; ++r)
                count += game_->getPlayerResNum(player, static_cast<Board::Resource>(r));
            if (count > most) { most = count; best = player; }
        }
        chooseVictim(static_cast<int>(best));
        return;
    }
    if (phase_ != QStringLiteral("actions")) { block(); return; }
    if (++bot_turn_steps_ > 20) { endTurn(); return; }
    if (!bot_played_card_) {
        const auto cards = game_->getPlayerDevCards(currentPlayerId());
        for (const auto type : {Board::DevelopmentCard::VICTORY_POINT, Board::DevelopmentCard::KNIGHT,
                                Board::DevelopmentCard::INVENTION, Board::DevelopmentCard::ROAD_BUILDING,
                                Board::DevelopmentCard::MONOPOLY}) {
            const auto it = cards.find(type);
            if (it == cards.end() || it->second <= 0) continue;
            bot_played_card_ = true;
            int resource = 1;
            int most = -1;
            for (int r = 1; r <= Board::TERRITORIESNUM; ++r) {
                int count = 0;
                for (int h = 0; h < game_->getHexCount(); ++h) {
                    if (game_->isFog(h) || h == game_->getRobbersIndx()) continue;
                    const auto& hex = game_->getHex(h);
                    if (hex->getResource() != static_cast<Board::Resource>(r)) continue;
                    const int number = hex->getNum();
                    const int weights[] = {0, 0, 1, 2, 3, 4, 5, 0, 5, 4, 3, 2, 1};
                    for (int v = 0; v < Board::HEXVERTNUM; ++v) {
                        const auto vertex = hex->getVertex(v);
                        const auto& node = game_->getFieldCell(vertex.first, vertex.second);
                        if (node->getPlayer() != Board::PlayerNum::NONE && node->getPlayer() != currentPlayerId())
                            count += (number >= 2 && number <= 12 ? weights[number] : 0) *
                                     (node->getType() == Board::BuildingType::CITY ? 2 : 1);
                    }
                }
                if (count > most) { most = count; resource = r; }
            }
            playDevelopmentCard(static_cast<int>(type), type == Board::DevelopmentCard::KNIGHT ? -1 : resource);
            return;
        }
    }
    std::pair<int, int> bestRoute{-1, -1};
    Board::BuildingType bestRouteType = Board::BuildingType::NONE;
    int bestRouteScore = -1;
    for (const auto type : {Board::BuildingType::CITY, Board::BuildingType::VILLAGE,
                            Board::BuildingType::ROAD, Board::BuildingType::SHIP}) {
        if (type == Board::BuildingType::SHIP && !game_->hasSea()) continue;
        if (!game_->checkCards(type)) continue;
        pending_building_ = static_cast<int>(type);
        refreshTargets();
        const auto target = botBestTarget();
        if (target.first < 0) continue;
        if (bot_difficulty_ != 2 || (type != Board::BuildingType::ROAD && type != Board::BuildingType::SHIP)) {
            buildAt(target.first, target.second);
            return;
        }
        const int score = botRouteScore(target.first, target.second);
        if (score > bestRouteScore) { bestRouteScore = score; bestRoute = target; bestRouteType = type; }
    }
    if (bot_difficulty_ == 2 && game_->hasSea() && !bot_move_checked_) {
        bot_move_checked_ = true;
        std::pair<int, int> source{-1, -1}, destination{-1, -1};
        int bestGain = 8;
        for (int x = 0; x < game_->getFieldHeight(); ++x) {
            for (int y = 0; y < game_->getFieldWidth(); ++y) {
                if (!game_->canMoveShip(x, y)) continue;
                const int oldScore = botRouteScore(x, y);
                for (int nx = 0; nx < game_->getFieldHeight(); ++nx) {
                    for (int ny = 0; ny < game_->getFieldWidth(); ++ny) {
                        const auto& edge = game_->getFieldCell(nx, ny);
                        if (!edge || edge->getType() != Board::BuildingType::ROAD ||
                            edge->getPlayer() != Board::PlayerNum::NONE ||
                            game_->routeTerrain(nx, ny).empty() || !game_->canMoveShipTo(x, y, nx, ny)) continue;
                        const int gain = botRouteScore(nx, ny) - oldScore;
                        if (gain > bestGain) {
                            bestGain = gain;
                            source = {x, y};
                            destination = {nx, ny};
                        }
                    }
                }
            }
        }
        if (source.first >= 0 && game_->moveShip(source.first, source.second, destination.first, destination.second)) {
            finishAction(QStringLiteral("%1 переместил корабль.").arg(playerName(active_player_)));
            return;
        }
    }
    if (bestRoute.first >= 0) {
        pending_building_ = static_cast<int>(bestRouteType);
        refreshTargets();
        buildAt(bestRoute.first, bestRoute.second);
        return;
    }
    pending_building_ = 0;
    if (!bot_traded_) {
        if (bot_difficulty_ == 2) {
            std::array<int, Board::TERRITORIESNUM> hand{};
            for (int r = 1; r <= Board::TERRITORIESNUM; ++r)
                hand[static_cast<size_t>(r - 1)] = game_->getPlayerResNum(currentPlayerId(), static_cast<Board::Resource>(r));
            const int before = botHandValue(hand, game_->hasSea());
            int bestGain = 0;
            int bestOffer = 0;
            int bestWanted = 0;
            for (int offered = 1; offered <= Board::TERRITORIESNUM; ++offered) {
                const int rate = game_->tradeRate(currentPlayerId(), static_cast<Board::Resource>(offered));
                if (hand[static_cast<size_t>(offered - 1)] < rate) continue;
                for (int wanted = 1; wanted <= Board::TERRITORIESNUM; ++wanted) {
                    if (wanted == offered) continue;
                    auto after = hand;
                    after[static_cast<size_t>(offered - 1)] -= rate;
                    ++after[static_cast<size_t>(wanted - 1)];
                    const int gain = botHandValue(after, game_->hasSea()) - before;
                    if (gain > bestGain) { bestGain = gain; bestOffer = offered; bestWanted = wanted; }
                }
            }
            if (bestOffer) {
                bot_traded_ = true;
                trade(bestOffer, bestWanted);
                return;
            }
        } else {
            for (const int wanted : {4, 3, 1, 5, 2}) {
                if (game_->getPlayerResNum(currentPlayerId(), static_cast<Board::Resource>(wanted)) > 0) continue;
                for (int offered = 1; offered <= Board::TERRITORIESNUM; ++offered) {
                    if (offered == wanted) continue;
                    const auto resource = static_cast<Board::Resource>(offered);
                    if (game_->getPlayerResNum(currentPlayerId(), resource) < game_->tradeRate(currentPlayerId(), resource))
                        continue;
                    bot_traded_ = true;
                    trade(offered, wanted);
                    return;
                }
            }
        }
    }
    if (game_->checkCards(Board::BuildingType::DevCard)) { buyDevelopmentCard(); return; }
    endTurn();
}

void GameBridge::tapBoard(qreal x, qreal y, qreal width, qreal height)
{
    if (!game_ || botTurn() || width <= 0.0 || height <= 0.0) return;

    if (phase_ == QStringLiteral("chooseRaider") || phase_ == QStringLiteral("devChooseRaider")) {
        const qreal scale = boardScale(width, height, boardHeight(), boardWidth());
        qreal nearestDistance = std::numeric_limits<qreal>::max();
        int selected = -1;
        const int figures[] = {game_->getRobbersIndx(), game_->getPirateIndex()};
        for (int figure = 0; figure < 2; ++figure) {
            if (figures[figure] < 0) continue;
            const auto& hex = game_->getHex(figures[figure]);
            QPointF center = boardPoint(hex->getVertex(0).first - 1, hex->getVertex(0).second - 2,
                                        width, height);
            if (figure == 0) center.ry() -= 26.5 * scale;
            const qreal distance = QLineF(QPointF(x, y), center).length();
            if (distance < nearestDistance) {
                nearestDistance = distance;
                selected = figure;
            }
        }
        if (selected >= 0 && nearestDistance <= qMax<qreal>(30, 45 * scale))
            chooseRaider(selected == 1);
        return;
    }

    if (phase_ == QStringLiteral("robber") || phase_ == QStringLiteral("devRobber") ||
        phase_ == QStringLiteral("pirate") || phase_ == QStringLiteral("devPirate")) {
        int nearestHex = -1;
        qreal nearestDistance = std::numeric_limits<qreal>::max();
        for (int index = 0; index < game_->getHexCount(); ++index) {
            const auto& hex = game_->getHex(index);
            if (game_->isFog(index)) continue;
            const bool pirate = phase_ == QStringLiteral("pirate") || phase_ == QStringLiteral("devPirate");
            if (Board::isWater(hex->getResource()) != pirate)
                continue;
            const int centerX = hex->getVertex(0).first - 1;
            const int centerY = hex->getVertex(0).second - 2;
            const qreal distance = QLineF(QPointF(x, y), boardPoint(centerX, centerY, width, height)).length();
            if (distance < nearestDistance) {
                nearestDistance = distance;
                nearestHex = index;
            }
        }
        if (nearestHex >= 0 && nearestDistance <= 100.0 * boardScale(width, height, boardHeight(), boardWidth())) chooseHex(nearestHex);
        return;
    }

    if (pending_building_ == 0 || targets_.isEmpty()) return;

    const QPointF tap(x, y);
    const auto points = vertexPoints(width, height);
    int targetX = -1;
    int targetY = -1;
    qreal nearestDistance = std::numeric_limits<qreal>::max();
    const bool isRoad = pending_building_ == static_cast<int>(Board::BuildingType::ROAD) ||
                        pending_building_ == static_cast<int>(Board::BuildingType::SHIP);

    for (const auto& value : targets_) {
        const QVariantMap target = value.toMap();
        const int targetCellX = target.value(QStringLiteral("x")).toInt();
        const int targetCellY = target.value(QStringLiteral("y")).toInt();
        qreal distance = 0.0;

        if (isRoad) {
            const auto& road = game_->getFieldCell(targetCellX, targetCellY);
            if (!road || road->getVertexNum() < 2) continue;
            const auto first = road->getVertex(0);
            const auto second = road->getVertex(1);
            const auto firstIt = points.constFind(pointKey(first.first, first.second));
            const auto secondIt = points.constFind(pointKey(second.first, second.second));
            if (firstIt == points.cend() || secondIt == points.cend()) continue;
            distance = distanceToSegment(tap, firstIt.value(), secondIt.value());
        } else {
            const auto it = points.constFind(pointKey(targetCellX, targetCellY));
            if (it == points.cend()) continue;
            distance = QLineF(tap, it.value()).length();
        }

        if (distance < nearestDistance) {
            nearestDistance = distance;
            targetX = targetCellX;
            targetY = targetCellY;
        }
    }

    const qreal hitRadius = qMax<qreal>(isRoad ? 12.0 : 16.0,
        (isRoad ? 20.0 : 30.0) * boardScale(width, height, boardHeight(), boardWidth()));
    if (targetX >= 0 && nearestDistance <= hitRadius) buildAt(targetX, targetY);
}

void GameBridge::setStatus(const QString& message)
{
    status_ = message;
}

void GameBridge::refreshTargets()
{
    targets_.clear();
    if (!game_ || pending_building_ == 0) return;
    if (phase_ != QStringLiteral("setupVillage") &&
        phase_ != QStringLiteral("setupRoad") &&
        phase_ != QStringLiteral("moveShipFrom") &&
        phase_ != QStringLiteral("moveShipTo") &&
        phase_ != QStringLiteral("freeRoutes") &&
        phase_ != QStringLiteral("actions")) return;

    const auto building = static_cast<Board::BuildingType>(pending_building_);
    if (phase_ != QStringLiteral("moveShipFrom") && phase_ != QStringLiteral("moveShipTo") &&
        !game_->checkCards(building)) return;

    for (int x = 0; x < game_->getFieldHeight(); ++x) {
        for (int y = 0; y < game_->getFieldWidth(); ++y) {
            const auto& cell = game_->getFieldCell(x, y);
            if (!cell) continue;
            bool allowed = false;
            if (phase_ == QStringLiteral("moveShipFrom")) allowed = game_->canMoveShip(x, y);
            else if (phase_ == QStringLiteral("moveShipTo"))
                allowed = game_->canMoveShipTo(move_ship_x_, move_ship_y_, x, y);
            else allowed = game_->canBuild(building, x, y);
            if (!allowed) continue;

            QVariantMap target;
            target.insert(QStringLiteral("x"), x);
            target.insert(QStringLiteral("y"), y);
            targets_.push_back(target);
        }
    }
}

void GameBridge::buildAt(int x, int y)
{
    if (!game_ || pending_building_ == 0) return;
    const bool setup = phase_ == QStringLiteral("setupVillage") || phase_ == QStringLiteral("setupRoad");
    const auto building = static_cast<Board::BuildingType>(pending_building_);
    game_->changeCurPlayer(currentPlayerId());
    if (phase_ == QStringLiteral("moveShipFrom")) {
        if (!game_->canMoveShip(x, y)) return;
        move_ship_x_ = x;
        move_ship_y_ = y;
        phase_ = QStringLiteral("moveShipTo");
        refreshTargets();
        if (targets_.isEmpty()) {
            phase_ = QStringLiteral("actions");
            pending_building_ = 0;
            setStatus(QStringLiteral("Для этого корабля нет доступного нового места."));
        } else setStatus(QStringLiteral("Выберите новое место для корабля."));
        emit stateChanged();
        return;
    }
    if (phase_ == QStringLiteral("moveShipTo")) {
        if (game_->moveShip(move_ship_x_, move_ship_y_, x, y))
            finishAction(QStringLiteral("Корабль перемещён."));
        return;
    }

    const auto& cell = game_->getFieldCell(x, y);
    if (!cell || !game_->checkCards(building) || !game_->canBuild(building, x, y)) {
        setStatus(QStringLiteral("Здесь нельзя построить или не хватает ресурсов."));
        emit stateChanged();
        return;
    }

    game_->settle(building, x, y);
    const QString objectName = building == Board::BuildingType::SHIP
        ? QStringLiteral("корабль") : building == Board::BuildingType::ROAD
        ? QStringLiteral("дорогу")
        : (building == Board::BuildingType::CITY ? QStringLiteral("город") : QStringLiteral("поселение"));
    if (phase_ == QStringLiteral("setupVillage")) {
        if (setup_index_ >= player_count_) game_->giveStartingResources(x, y);
        phase_ = QStringLiteral("setupRoad");
        pending_building_ = static_cast<int>(Board::BuildingType::ROAD);
        setStatus(game_->hasSea()
            ? QStringLiteral("%1: выберите дорогу или корабль рядом с поселением.").arg(playerName(active_player_))
            : QStringLiteral("%1: теперь выберите дорогу рядом с поселением.").arg(playerName(active_player_)));
        beginGoldSelection();
    } else if (phase_ == QStringLiteral("setupRoad")) {
        advanceSetup();
    } else if (phase_ == QStringLiteral("freeRoutes")) {
        pending_building_ = 0;
        if (game_->freeRoutesRemaining() == 0) {
            finishAction(QStringLiteral("Бесплатное строительство завершено."));
            return;
        }
        setStatus(QStringLiteral("Можно бесплатно построить ещё одну дорогу или корабль."));
    } else {
        pending_building_ = 0;
        setStatus(QStringLiteral("Построено: %1.").arg(objectName));
        if (game_->isFinished()) {
            phase_ = QStringLiteral("finished");
            setStatus(QStringLiteral("Победитель: %1!").arg(playerName(active_player_)));
        }
    }

    const QString discoveries = takeDiscoveryMessage();
    if (!discoveries.isEmpty()) setStatus(status_ + QStringLiteral(" ") + discoveries);
    if (phase_ != QStringLiteral("finished") && phase_ != QStringLiteral("gold")) beginGoldSelection();
    refreshTargets();
    if (setup || phase_ == QStringLiteral("finished")) saveGame();
    emit stateChanged();
}

void GameBridge::chooseHex(int index)
{
    if (!game_ || index < 0 || index >= game_->getHexCount() || game_->isFog(index)) return;
    game_->changeCurPlayer(currentPlayerId());
    if (phase_ == QStringLiteral("pirate") || phase_ == QStringLiteral("devPirate")) {
        const bool knight = phase_ == QStringLiteral("devPirate");
        if (!(knight ? game_->playKnightPirate(index) : game_->movePirate(index))) {
            setStatus(QStringLiteral("Выберите другую морскую клетку."));
            emit stateChanged();
            return;
        }
        pending_card_ = 0;
        finishRaiderMove(true);
        return;
    }
    if (index == game_->getRobbersIndx() || Board::isWater(game_->getHex(index)->getResource())) {
        setStatus(QStringLiteral("Выберите другую сухопутную клетку."));
        emit stateChanged();
        return;
    }
    if (phase_ == QStringLiteral("devRobber")) {
        if (!game_->playKnightRobbers(index)) return;
        pending_card_ = 0;
        finishRaiderMove(false);
        return;
    }

    if (game_->moveRobbers(index)) finishRaiderMove(false);
}

void GameBridge::advanceSetup()
{
    ++setup_index_;
    if (setup_index_ >= static_cast<int>(setup_order_.size())) {
        game_->gotoNextGamePhase();
        game_->startTurn();
        active_player_ = setup_order_.back();
        game_->changeCurPlayer(currentPlayerId());
        phase_ = QStringLiteral("roll");
        pending_building_ = 0;
        setStatus(QStringLiteral("Расстановка завершена. Ход: %1. Бросаем кубики.").arg(playerName(active_player_)));
    } else {
        active_player_ = setup_order_[static_cast<size_t>(setup_index_)];
        game_->changeCurPlayer(currentPlayerId());
        phase_ = QStringLiteral("setupVillage");
        pending_building_ = static_cast<int>(Board::BuildingType::VILLAGE);
        setStatus(QStringLiteral("%1: выберите %2 поселение.")
                      .arg(playerName(active_player_))
                      .arg(setup_index_ >= player_count_ ? QStringLiteral("второе") : QStringLiteral("первое")));
    }
    refreshTargets();
}

void GameBridge::finishAction(const QString& message)
{
    pending_building_ = 0;
    phase_ = QStringLiteral("actions");
    setStatus(message);
    refreshTargets();
    if (game_ && game_->isFinished()) {
        phase_ = QStringLiteral("finished");
        setStatus(QStringLiteral("Победитель: %1!").arg(playerName(active_player_)));
        refreshTargets();
    }
    const QString discoveries = takeDiscoveryMessage();
    if (!discoveries.isEmpty()) setStatus(status_ + QStringLiteral(" ") + discoveries);
    if (phase_ != QStringLiteral("finished") && phase_ != QStringLiteral("gold")) beginGoldSelection();
    refreshTargets();
    if (phase_ == QStringLiteral("finished")) saveGame();
    emit stateChanged();
}

QString GameBridge::takeDiscoveryMessage()
{
    const auto discoveries = game_->takeDiscoveries();
    if (discoveries.empty()) return {};
    QStringList names;
    for (const auto resource : discoveries) {
        if (resource == Board::Resource::DESERT) names.append(QStringLiteral("пустыня"));
        else if (resource == Board::Resource::TUNDRA) names.append(QStringLiteral("тундра"));
        else if (resource == Board::Resource::ORIGINAL_DESERT)
            names.append(map_layout_ != static_cast<int>(Board::MapLayout::CUSTOM) && gameAppearanceMode() == 1
                         ? QStringLiteral("тундра") : QStringLiteral("пустыня"));
        else if (resource == Board::Resource::SEA)
            names.append(map_layout_ == static_cast<int>(Board::MapLayout::CUSTOM) ||
                         map_layout_ == static_cast<int>(Board::MapLayout::PROMISED_LAND) ||
                         map_layout_ == static_cast<int>(Board::MapLayout::HOPE_ISLAND) || gameAppearanceMode() == 0
                         ? QStringLiteral("море") : gameAppearanceMode() == 1 ? QStringLiteral("тундра")
                                                                          : QStringLiteral("пустыня"));
        else if (resource == Board::Resource::GOLD) names.append(QStringLiteral("золото"));
        else names.append(resourceName(static_cast<int>(resource)).toLower());
    }
    return QStringLiteral("Открыто: %1.").arg(names.join(QStringLiteral(", ")));
}

Board::PlayerNum GameBridge::currentPlayerId() const
{
    return static_cast<Board::PlayerNum>(active_player_);
}

QPointF GameBridge::boardPoint(int x, int y, qreal width, qreal height) const
{
    const qreal scale = boardScale(width, height, boardHeight(), boardWidth());
    return QPointF(width / 2.0 + (y - (boardWidth() - 1) / 2.0) * 43.3012701892 * scale,
                   height / 2.0 + (x - (boardHeight() - 1) / 2.0) * 75.0 * scale);
}

QHash<QString, QPointF> GameBridge::vertexPoints(qreal width, qreal height) const
{
    QHash<QString, QPointF> points;
    if (!game_) return points;

    for (int index = 0; index < game_->getHexCount(); ++index) {
        const auto& hex = game_->getHex(index);
        const QPointF center = boardPoint(hex->getVertex(0).first - 1,
                                          hex->getVertex(0).second - 2,
                                          width, height);
        for (int corner = 0; corner < static_cast<int>(hex->getVertexNum()); ++corner) {
            const auto vertex = hex->getVertex(corner);
            points.insert(pointKey(vertex.first, vertex.second),
                          center + cornerOffset(corner) * boardScale(width, height, boardHeight(), boardWidth()));
        }
    }
    return points;
}

QString GameBridge::pointKey(int x, int y)
{
    return QStringLiteral("%1:%2").arg(x).arg(y);
}
