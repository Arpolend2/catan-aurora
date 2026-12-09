#include "MapEditor.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QVariantMap>
#include <algorithm>

namespace {

QString mapsPath()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .filePath(QStringLiteral("custom-maps.json"));
}

QVariantMap point(const Board::Coordinate& p)
{
    return {{QStringLiteral("x"), p.first}, {QStringLiteral("y"), p.second}};
}

QJsonObject mapObject(const Board::CustomMap& map)
{
    QJsonArray tiles, harbors;
    for (const auto& tile : map.tiles) {
        QJsonArray values;
        values.append(tile.resource);
        values.append(tile.number);
        tiles.append(values);
    }
    for (const auto& harbor : map.harbors) {
        QJsonArray values;
        for (int value : {harbor.first.first, harbor.first.second, harbor.second.first,
                          harbor.second.second, harbor.hexCenter.first, harbor.hexCenter.second,
                          static_cast<int>(harbor.resource)})
            values.append(value);
        harbors.append(values);
    }
    return {{QStringLiteral("tiles"), tiles}, {QStringLiteral("harbors"), harbors}};
}

bool readIntegers(const QJsonValue& value, int expected, std::vector<int>& result)
{
    if (!value.isArray() || value.toArray().size() != expected) return false;
    for (const auto& item : value.toArray()) {
        if (!item.isDouble()) return false;
        const double number = item.toDouble();
        if (number < -10000 || number > 10000 || number != static_cast<int>(number)) return false;
        result.push_back(static_cast<int>(number));
    }
    return true;
}

bool readMapObject(const QJsonObject& object, Board::CustomMap& map)
{
    const auto tiles = object.value(QStringLiteral("tiles"));
    const auto harbors = object.value(QStringLiteral("harbors"));
    if (!tiles.isArray() || tiles.toArray().size() != static_cast<int>(Board::customMapCenters().size()) ||
        !harbors.isArray() || harbors.toArray().size() > 100) return false;
    Board::CustomMap candidate;
    for (const auto& tile : tiles.toArray()) {
        std::vector<int> values;
        if (!readIntegers(tile, 2, values)) return false;
        candidate.tiles.push_back({values[0], values[1]});
    }
    for (const auto& harbor : harbors.toArray()) {
        std::vector<int> v;
        if (!readIntegers(harbor, 7, v)) return false;
        candidate.harbors.push_back({{v[0], v[1]}, {v[2], v[3]}, {v[4], v[5]},
                                     static_cast<Board::Resource>(v[6])});
    }
    if (!Board::validateCustomMap(candidate)) return false;
    map = std::move(candidate);
    return true;
}

Board::BoardTopology topologyFor(const Board::CustomMap& map)
{
    const auto centers = Board::customMapCenters();
    std::vector<Board::TerrainHex> terrain;
    for (size_t i = 0; i < centers.size(); ++i)
        terrain.push_back({centers[i], !Board::isWater(map.tiles[i].resource),
                           map.tiles[i].resource == Board::RANDOM_FOG_RESOURCE});
    return Board::BoardTopology(terrain);
}

bool matches(const Board::Harbor& harbor, const Board::TopologyEdge& edge)
{
    return std::min(harbor.first, harbor.second) == edge.vertices[0] &&
           std::max(harbor.first, harbor.second) == edge.vertices[1];
}

} // namespace

MapEditor::MapEditor(QObject* parent) : QObject(parent)
{
    readMaps();
}

QStringList MapEditor::savedNames() const
{
    QStringList names;
    for (const auto& map : maps_) names.append(map.name);
    return names;
}

QString MapEditor::draftName() const { return draft_name_; }
QString MapEditor::status() const { return status_; }

const Board::CustomMap* MapEditor::savedMap(int index) const
{
    return index >= 0 && index < static_cast<int>(maps_.size()) ? &maps_[static_cast<size_t>(index)].map : nullptr;
}

QByteArray MapEditor::encodeMap(const Board::CustomMap& map)
{
    return QJsonDocument(mapObject(map)).toJson(QJsonDocument::Compact);
}

bool MapEditor::decodeMap(const QByteArray& data, Board::CustomMap& map)
{
    QJsonParseError error;
    const auto doc = QJsonDocument::fromJson(data, &error);
    return error.error == QJsonParseError::NoError && doc.isObject() && readMapObject(doc.object(), map);
}

QVariantList MapEditor::tiles() const
{
    QVariantList result;
    const auto centers = Board::customMapCenters();
    for (size_t i = 0; i < draft_.tiles.size(); ++i) {
        QVariantMap item = point(centers[i]);
        item.insert(QStringLiteral("index"), static_cast<int>(i));
        item.insert(QStringLiteral("resource"), draft_.tiles[i].resource);
        item.insert(QStringLiteral("number"), draft_.tiles[i].number);
        result.append(item);
    }
    return result;
}

QVariantList MapEditor::coastalEdges() const
{
    QVariantList result;
    if (draft_.tiles.size() != Board::customMapCenters().size()) return result;
    const auto topology = topologyFor(draft_);
    for (const auto& entry : topology.edges()) {
        const auto& edge = entry.second;
        if (!edge.allowsRoad || !edge.allowsShip) continue;
        QVariantMap item = point(edge.position);
        item.insert(QStringLiteral("first"), point(edge.vertices[0]));
        item.insert(QStringLiteral("second"), point(edge.vertices[1]));
        int resource = -1;
        for (const auto& harbor : draft_.harbors)
            if (matches(harbor, edge)) resource = static_cast<int>(harbor.resource);
        item.insert(QStringLiteral("resource"), resource);
        result.append(item);
    }
    return result;
}

void MapEditor::beginNew()
{
    utility::Random random(static_cast<unsigned int>(QDateTime::currentMSecsSinceEpoch()));
    Board::Catan board(random, 4, false, Board::MapLayout::GENERATED);
    draft_ = {};
    for (int i = 0; i < board.getHexCount(); ++i)
        draft_.tiles.push_back({static_cast<int>(board.getHex(i)->getResource()), board.getHex(i)->getNum()});
    editing_index_ = -1;
    draft_name_.clear();
    status_ = QStringLiteral("Выберите местность и нажмите на клетку. Гавани добавляются отдельно.");
    emit changed();
}

void MapEditor::beginEdit(int index)
{
    const auto* map = savedMap(index);
    if (!map) { setError(QStringLiteral("Карта не найдена.")); return; }
    draft_ = *map;
    editing_index_ = index;
    draft_name_ = maps_[static_cast<size_t>(index)].name;
    status_ = QStringLiteral("Редактирование сохранённой карты.");
    emit changed();
}

bool MapEditor::useSavedTemplate(int index)
{
    const auto* map = savedMap(index);
    if (!map) { setError(QStringLiteral("Карта-шаблон не найдена.")); return false; }
    draft_ = *map;
    editing_index_ = -1;
    draft_name_.clear();
    status_ = QStringLiteral("Создана копия сохранённой карты.");
    emit changed();
    return true;
}

bool MapEditor::useStandardTemplate(int layout, int appearanceMode)
{
    if (layout < 0 || layout > static_cast<int>(Board::MapLayout::HOPE_ISLAND) ||
        layout == static_cast<int>(Board::MapLayout::CUSTOM) || appearanceMode < 0 || appearanceMode > 2) {
        setError(QStringLiteral("Неизвестный шаблон карты."));
        return false;
    }
    utility::Random random(static_cast<unsigned int>(QDateTime::currentMSecsSinceEpoch()));
    Board::Catan board(random, 4, false, static_cast<Board::MapLayout>(layout));
    const auto centers = Board::customMapCenters();
    Board::CustomMap candidate;
    const bool fixedSea = layout == static_cast<int>(Board::MapLayout::PROMISED_LAND) ||
                          layout == static_cast<int>(Board::MapLayout::HOPE_ISLAND);
    const int themedSea = fixedSea || appearanceMode == 0 ? static_cast<int>(Board::Resource::SEA) :
                          appearanceMode == 1 ? static_cast<int>(Board::Resource::TUNDRA) :
                                                static_cast<int>(Board::Resource::DESERT);
    candidate.tiles.resize(centers.size(), {themedSea, 0});
    const int dx = board.getFieldHeight() == Board::FIELDHEIGHT ? 4 : 0;
    const int dy = board.getFieldWidth() == Board::FIELDWIDTH ? 8 : 0;
    for (int i = 0; i < board.getHexCount(); ++i) {
        const auto& hex = board.getHex(i);
        const auto vertex = hex->getVertex(0);
        const Board::Coordinate center{vertex.first - 1 + dx, vertex.second - 2 + dy};
        const auto found = std::find(centers.begin(), centers.end(), center);
        if (found == centers.end()) {
            setError(QStringLiteral("Не удалось преобразовать шаблон карты."));
            return false;
        }
        int resource = static_cast<int>(hex->getResource());
        if (resource == static_cast<int>(Board::Resource::SEA)) resource = themedSea;
        if (resource == static_cast<int>(Board::Resource::ORIGINAL_DESERT))
            resource = appearanceMode == 1 ? static_cast<int>(Board::Resource::TUNDRA)
                                          : static_cast<int>(Board::Resource::DESERT);
        candidate.tiles[static_cast<size_t>(found - centers.begin())] = board.isFog(i)
            ? utility::cellInfo{Board::RANDOM_FOG_RESOURCE, 0}
            : utility::cellInfo{resource, hex->getNum()};
    }
    const auto topology = topologyFor(candidate);
    for (auto harbor : board.getHarbors()) {
        harbor.first.first += dx; harbor.first.second += dy;
        harbor.second.first += dx; harbor.second.second += dy;
        harbor.hexCenter.first += dx; harbor.hexCenter.second += dy;
        const Board::Coordinate position{(harbor.first.first + harbor.second.first) / 2,
                                         (harbor.first.second + harbor.second.second) / 2};
        const auto edge = topology.edges().find(position);
        const auto land = std::find(centers.begin(), centers.end(), harbor.hexCenter);
        if (edge != topology.edges().end() && edge->second.allowsRoad && edge->second.allowsShip &&
            land != centers.end() && !Board::isWater(candidate.tiles[static_cast<size_t>(land - centers.begin())].resource) &&
            candidate.tiles[static_cast<size_t>(land - centers.begin())].resource != Board::RANDOM_FOG_RESOURCE)
            candidate.harbors.push_back(harbor);
    }
    std::string error;
    if (!Board::validateCustomMap(candidate, &error)) {
        setError(QString::fromUtf8(error.c_str()));
        return false;
    }
    draft_ = std::move(candidate);
    editing_index_ = -1;
    draft_name_.clear();
    status_ = QStringLiteral("Создана карта на основе шаблона.");
    emit changed();
    return true;
}

void MapEditor::setTile(int index, int resource, int number)
{
    const bool unnumbered = Board::isWater(resource) || resource == Board::RANDOM_FOG_RESOURCE;
    if (index < 0 || index >= static_cast<int>(draft_.tiles.size()) ||
        resource <= 0 || resource > static_cast<int>(Board::Resource::ORIGINAL_DESERT) ||
        (!unnumbered && (number < 2 || number > 12 || number == 7))) {
        setError(QStringLiteral("Недопустимая клетка или число."));
        return;
    }
    auto candidate = draft_;
    candidate.tiles[static_cast<size_t>(index)] = {resource, unnumbered ? 0 : number};
    const auto topology = topologyFor(candidate);
    for (const auto& harbor : candidate.harbors) {
        const Board::Coordinate pos = {(harbor.first.first + harbor.second.first) / 2,
                                       (harbor.first.second + harbor.second.second) / 2};
        const auto edge = topology.edges().find(pos);
        bool validLand = false;
        if (edge != topology.edges().end()) {
            for (int hex : edge->second.hexes)
                if (Board::customMapCenters()[static_cast<size_t>(hex)] == harbor.hexCenter &&
                    !Board::isWater(candidate.tiles[static_cast<size_t>(hex)].resource) &&
                    candidate.tiles[static_cast<size_t>(hex)].resource != Board::RANDOM_FOG_RESOURCE)
                    validLand = true;
        }
        if (edge == topology.edges().end() || !edge->second.allowsRoad || !edge->second.allowsShip || !validLand) {
            setError(QStringLiteral("Сначала удалите гавань, которую затронет изменение берега."));
            return;
        }
    }
    draft_ = std::move(candidate);
    status_ = QStringLiteral("Клетка изменена.");
    emit changed();
}

void MapEditor::setHarbor(int x, int y, int resource)
{
    if (draft_.tiles.size() != Board::customMapCenters().size() || resource < -1 || resource > 5) {
        setError(QStringLiteral("Недопустимый тип гавани."));
        return;
    }
    const auto topology = topologyFor(draft_);
    const auto found = topology.edges().find({x, y});
    if (found == topology.edges().end() || !found->second.allowsRoad || !found->second.allowsShip) {
        setError(QStringLiteral("Гавань можно разместить только на побережье."));
        return;
    }
    const auto& edge = found->second;
    auto candidate = draft_;
    candidate.harbors.erase(std::remove_if(candidate.harbors.begin(), candidate.harbors.end(),
        [&edge](const Board::Harbor& harbor) { return matches(harbor, edge); }), candidate.harbors.end());
    if (resource >= 0) {
        for (const auto& harbor : candidate.harbors)
            if (harbor.first == edge.vertices[0] || harbor.first == edge.vertices[1] ||
                harbor.second == edge.vertices[0] || harbor.second == edge.vertices[1]) {
                setError(QStringLiteral("Гавани не могут иметь общий причал."));
                return;
            }
        const auto centers = Board::customMapCenters();
        for (int hex : edge.hexes) {
            if (Board::isWater(candidate.tiles[static_cast<size_t>(hex)].resource) ||
                candidate.tiles[static_cast<size_t>(hex)].resource == Board::RANDOM_FOG_RESOURCE) continue;
            candidate.harbors.push_back({edge.vertices[0], edge.vertices[1], centers[static_cast<size_t>(hex)],
                                         static_cast<Board::Resource>(resource)});
            break;
        }
    }
    draft_ = std::move(candidate);
    status_ = resource < 0 ? QStringLiteral("Гавань удалена.") : QStringLiteral("Гавань установлена.");
    emit changed();
}

void MapEditor::setError(const QString& message)
{
    status_ = message;
    emit changed();
}

void MapEditor::readMaps()
{
    QFile file(mapsPath());
    if (!file.exists()) return;
    if (!file.open(QIODevice::ReadOnly) || file.size() > 1024 * 1024) {
        storage_valid_ = false;
        status_ = QStringLiteral("Не удалось прочитать список карт: %1").arg(file.errorString());
        return;
    }
    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(file.readAll(), &error);
    const auto root = document.object();
    if (file.error() != QFile::NoError || error.error != QJsonParseError::NoError || !document.isObject() ||
        root.value(QStringLiteral("version")).toInt(-1) != 1 ||
        !root.value(QStringLiteral("maps")).isArray() || root.value(QStringLiteral("maps")).toArray().size() > 100) {
        storage_valid_ = false;
        status_ = QStringLiteral("Список карт повреждён; он не будет перезаписан.");
        return;
    }
    for (const auto& value : root.value(QStringLiteral("maps")).toArray()) {
        const auto object = value.toObject();
        NamedMap entry;
        entry.name = object.value(QStringLiteral("name")).toString().trimmed();
        if (!value.isObject() || entry.name.isEmpty() || entry.name.size() > 80 ||
            !object.value(QStringLiteral("map")).isObject() ||
            !readMapObject(object.value(QStringLiteral("map")).toObject(), entry.map)) {
            maps_.clear();
            storage_valid_ = false;
            status_ = QStringLiteral("Список карт повреждён; он не будет перезаписан.");
            return;
        }
        maps_.push_back(std::move(entry));
    }
}

bool MapEditor::writeMaps(const std::vector<NamedMap>& maps)
{
    if (!storage_valid_) {
        setError(QStringLiteral("Список карт повреждён или недоступен; сохранение отменено."));
        return false;
    }
    QJsonArray array;
    for (const auto& map : maps)
        array.append(QJsonObject{{QStringLiteral("name"), map.name}, {QStringLiteral("map"), mapObject(map.map)}});
    const QByteArray data = QJsonDocument(QJsonObject{{QStringLiteral("version"), 1},
                                                      {QStringLiteral("maps"), array}}).toJson();
    const QString path = mapsPath();
    if (!QDir().mkpath(QFileInfo(path).absolutePath())) {
        setError(QStringLiteral("Не удалось создать каталог карт."));
        return false;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()) {
        setError(QStringLiteral("Не удалось сохранить список карт: %1").arg(file.errorString()));
        return false;
    }
    return true;
}

bool MapEditor::saveDraft(const QString& name)
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty() || trimmed.size() > 80) {
        setError(QStringLiteral("Укажите название карты длиной до 80 символов."));
        return false;
    }
    std::string error;
    if (!Board::validateCustomMap(draft_, &error)) {
        setError(QString::fromUtf8(error.c_str()));
        return false;
    }
    if (!Board::separatedCustomRedNumbers(draft_)) {
        setError(QStringLiteral("Числа 6 и 8 не должны находиться на соседних клетках."));
        return false;
    }
    std::vector<NamedMap> updated{{trimmed, draft_}};
    if (!writeMaps(updated)) return false;
    maps_ = std::move(updated);
    editing_index_ = -1;
    draft_name_ = trimmed;
    status_ = QStringLiteral("Карта сохранена.");
    emit changed();
    return true;
}

bool MapEditor::removeMap(int index)
{
    if (!savedMap(index)) { setError(QStringLiteral("Карта не найдена.")); return false; }
    auto updated = maps_;
    updated.erase(updated.begin() + index);
    if (!writeMaps(updated)) return false;
    maps_ = std::move(updated);
    editing_index_ = -1;
    status_ = QStringLiteral("Карта удалена.");
    emit changed();
    return true;
}
