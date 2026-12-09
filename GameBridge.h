#pragma once

#include <QObject>
#include <QHash>
#include <QPointF>
#include <QVariantList>
#include <QFutureWatcher>
#include <QStringList>

#include <memory>
#include <vector>

#include "Model/Board.h"
#include "MapEditor.h"
#include "Utility/random.h"

class GameBridge final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool started READ started NOTIFY stateChanged)
    Q_PROPERTY(bool hasSavedGame READ hasSavedGame NOTIFY saveStateChanged)
    Q_PROPERTY(bool saving READ saving NOTIFY saveStateChanged)
    Q_PROPERTY(bool leavingGame READ leavingGame NOTIFY saveStateChanged)
    Q_PROPERTY(QObject* mapEditor READ mapEditor CONSTANT)
    Q_PROPERTY(int appearanceMode READ appearanceMode WRITE setAppearanceMode NOTIFY appearanceChanged)
    Q_PROPERTY(int gameAppearanceMode READ gameAppearanceMode NOTIFY gameAppearanceChanged)
    Q_PROPERTY(QString appearanceError READ appearanceError NOTIFY appearanceChanged)
    Q_PROPERTY(QStringList playerNames READ playerNames NOTIFY gameAppearanceChanged)
    Q_PROPERTY(int activePlayer READ activePlayer NOTIFY stateChanged)
    Q_PROPERTY(int playerCount READ playerCount NOTIFY stateChanged)
    Q_PROPERTY(int selectedBuild READ selectedBuild NOTIFY stateChanged)
    Q_PROPERTY(bool balancedLayout READ balancedLayout NOTIFY stateChanged)
    Q_PROPERTY(int mapLayout READ mapLayout NOTIFY stateChanged)
    Q_PROPERTY(QString customMapName READ customMapName NOTIFY stateChanged)
    Q_PROPERTY(bool seaMap READ seaMap NOTIFY stateChanged)
    Q_PROPERTY(int boardHeight READ boardHeight NOTIFY stateChanged)
    Q_PROPERTY(int boardWidth READ boardWidth NOTIFY stateChanged)
    Q_PROPERTY(int goldRemaining READ goldRemaining NOTIFY stateChanged)
    Q_PROPERTY(int discardRemaining READ discardRemaining NOTIFY stateChanged)
    Q_PROPERTY(QVariantList raiderVictims READ raiderVictims NOTIFY stateChanged)
    Q_PROPERTY(bool robberOnBoard READ robberOnBoard NOTIFY stateChanged)
    Q_PROPERTY(bool pirateOnBoard READ pirateOnBoard NOTIFY stateChanged)
    Q_PROPERTY(bool botTurn READ botTurn NOTIFY stateChanged)
    Q_PROPERTY(int botCount READ botCount NOTIFY stateChanged)
    Q_PROPERTY(int botDifficulty READ botDifficulty NOTIFY stateChanged)
    Q_PROPERTY(QString phase READ phase NOTIFY stateChanged)
    Q_PROPERTY(QString status READ status NOTIFY stateChanged)
    Q_PROPERTY(QVariantList boardCells READ boardCells NOTIFY stateChanged)
    Q_PROPERTY(QVariantList resources READ resources NOTIFY stateChanged)
    Q_PROPERTY(QVariantList affordableBuilds READ affordableBuilds NOTIFY stateChanged)
    Q_PROPERTY(QVariantList scores READ scores NOTIFY stateChanged)
    Q_PROPERTY(QVariantList developmentCards READ developmentCards NOTIFY stateChanged)
    Q_PROPERTY(QVariantList placementTargets READ placementTargets NOTIFY stateChanged)
    Q_PROPERTY(QVariantList lastRoll READ lastRoll NOTIFY stateChanged)

public:
    explicit GameBridge(QObject* parent = nullptr);
    ~GameBridge() override;

    bool started() const;
    bool hasSavedGame() const;
    bool saving() const;
    bool leavingGame() const;
    QObject* mapEditor();
    int appearanceMode() const;
    int gameAppearanceMode() const;
    QString appearanceError() const;
    QStringList playerNames() const;
    void setAppearanceMode(int mode);
    int activePlayer() const;
    int playerCount() const;
    int selectedBuild() const;
    bool balancedLayout() const;
    int mapLayout() const;
    QString customMapName() const;
    bool seaMap() const;
    int boardHeight() const;
    int boardWidth() const;
    int goldRemaining() const;
    int discardRemaining() const;
    QVariantList raiderVictims() const;
    bool robberOnBoard() const;
    bool pirateOnBoard() const;
    bool botTurn() const;
    int botCount() const;
    int botDifficulty() const;
    QString phase() const;
    QString status() const;
    QVariantList boardCells() const;
    QVariantList resources() const;
    QVariantList affordableBuilds() const;
    QVariantList scores() const;
    QVariantList developmentCards() const;
    QVariantList placementTargets() const;
    QVariantList lastRoll() const;

    Q_INVOKABLE void startGame(int playerCount, bool balanced = false, int mapLayout = 0, int botCount = 0,
                               int botDifficulty = 1);
    Q_INVOKABLE void startCustomGame(int playerCount, int botCount, int mapIndex, int botDifficulty = 1);
    Q_INVOKABLE void rollDice();
    Q_INVOKABLE void selectBuild(int buildingType);
    Q_INVOKABLE void buyDevelopmentCard();
    Q_INVOKABLE void playDevelopmentCard(int cardType, int extraData = -1);
    Q_INVOKABLE void trade(int ownedResource, int requiredResource);
    Q_INVOKABLE QVariantMap tradeOptions(const QVariantList& amounts) const;
    Q_INVOKABLE bool exchange(const QVariantList& amounts, int partner, int expectedPlayer);
    Q_INVOKABLE QString playerName(int player) const;
    Q_INVOKABLE void endTurn();
    Q_INVOKABLE void tapBoard(qreal x, qreal y, qreal width, qreal height);
    Q_INVOKABLE void chooseRaider(bool pirate);
    Q_INVOKABLE void chooseSetupRoute(bool ship);
    Q_INVOKABLE void selectShipMove();
    Q_INVOKABLE void cancelShipMove();
    Q_INVOKABLE void chooseGold(int resource);
    Q_INVOKABLE void discard(int resource);
    Q_INVOKABLE void finishFreeRoutes();
    Q_INVOKABLE void chooseVictim(int player);
    Q_INVOKABLE void returnToMenu();
    Q_INVOKABLE bool saveGame();
    Q_INVOKABLE bool loadGame();
    Q_INVOKABLE void choosePirateFrame();
    Q_INVOKABLE void takeControl();

signals:
    void stateChanged();
    void saveStateChanged();
    void appearanceChanged();
    void gameAppearanceChanged();

private:
    void startPendingSave();
    void finishReturnToMenu();
    void setStatus(const QString& message);
    void startGameInternal(int playerCount, bool balanced, int mapLayout, int botCount, int botDifficulty,
                           const Board::CustomMap* customMap, const QString& customName = {});
    void refreshTargets();
    void buildAt(int x, int y);
    void chooseHex(int index);
    void advanceSetup();
    void finishAction(const QString& message);
    QString takeDiscoveryMessage();
    void beginGoldSelection();
    void finishRaiderMove(bool pirate);
    void scheduleBot();
    void runBotStep();
    int botVillageScore(int x, int y) const;
    std::pair<int, int> botBestTarget() const;
    int botResourceNeed(int resource) const;
    int botRouteScore(int x, int y) const;
    int botRaiderScore(int index, bool pirate) const;
    Board::PlayerNum currentPlayerId() const;
    QPointF boardPoint(int x, int y, qreal width, qreal height) const;
    QHash<QString, QPointF> vertexPoints(qreal width, qreal height) const;
    static QString pointKey(int x, int y);

    std::unique_ptr<utility::Random> random_;
    std::unique_ptr<Board::Catan> game_;
    MapEditor map_editor_;
    int appearance_mode_ = 0;
    int game_appearance_mode_ = 0;
    QString appearance_error_;
    Board::CustomMap custom_map_;
    QString custom_map_name_;
    bool legacy_promised_land_ = false;
    bool legacy_hope_island_ = false;
    int player_count_ = 0;
    int active_player_ = 0;
    int setup_index_ = 0;
    int pending_building_ = 0;
    int pending_card_ = 0;
    bool balanced_layout_ = false;
    int map_layout_ = 0;
    unsigned int game_seed_ = 0;
    int move_ship_x_ = -1;
    int move_ship_y_ = -1;
    int gold_resume_player_ = 0;
    QString gold_resume_phase_;
    QString gold_resume_status_;
    std::vector<int> discard_remaining_;
    int discard_resume_player_ = 0;
    bool victim_pirate_ = false;
    int bot_count_ = 0;
    int bot_difficulty_ = 1;
    bool bot_scheduled_ = false;
    quint64 bot_generation_ = 0;
    int bot_turn_steps_ = 0;
    bool bot_traded_ = false;
    bool bot_played_card_ = false;
    bool bot_move_checked_ = false;
    bool bot_blocked_ = false;
    std::pair<int, int> bot_setup_village_ = {-1, -1};
    std::vector<int> setup_order_;
    QString phase_ = QStringLiteral("menu");
    QString status_;
    QVariantList targets_;
    QVariantList last_roll_;
    QFutureWatcher<QString> save_watcher_;
    QByteArray pending_save_;
    bool save_in_progress_ = false;
    bool leaving_game_ = false;
};
