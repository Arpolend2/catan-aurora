#pragma once

#include <QObject>
#include <QByteArray>
#include <QVariantList>
#include <QStringList>

#include "Model/Board.h"

class MapEditor final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList savedNames READ savedNames NOTIFY changed)
    Q_PROPERTY(QVariantList tiles READ tiles NOTIFY changed)
    Q_PROPERTY(QVariantList coastalEdges READ coastalEdges NOTIFY changed)
    Q_PROPERTY(QString draftName READ draftName NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)

public:
    explicit MapEditor(QObject* parent = nullptr);
    QStringList savedNames() const;
    QVariantList tiles() const;
    QVariantList coastalEdges() const;
    QString draftName() const;
    QString status() const;
    const Board::CustomMap* savedMap(int index) const;
    static QByteArray encodeMap(const Board::CustomMap& map);
    static bool decodeMap(const QByteArray& data, Board::CustomMap& map);

    Q_INVOKABLE void beginNew();
    Q_INVOKABLE void beginEdit(int index);
    Q_INVOKABLE bool useStandardTemplate(int layout, int appearanceMode = 0);
    Q_INVOKABLE bool useSavedTemplate(int index);
    Q_INVOKABLE void setTile(int index, int resource, int number);
    Q_INVOKABLE void setHarbor(int x, int y, int resource);
    Q_INVOKABLE bool saveDraft(const QString& name);
    Q_INVOKABLE bool removeMap(int index);

signals:
    void changed();

private:
    struct NamedMap { QString name; Board::CustomMap map; };
    bool writeMaps(const std::vector<NamedMap>& maps);
    void readMaps();
    void setError(const QString& message);
    Board::CustomMap draft_;
    QString draft_name_;
    QString status_;
    int editing_index_ = -1;
    bool storage_valid_ = true;
    std::vector<NamedMap> maps_;
};
