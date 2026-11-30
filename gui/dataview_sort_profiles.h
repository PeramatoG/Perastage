#pragma once

#include "colorstore.h"
#include "tables/table_schema.h"
#include "table_column_indices.h"

namespace DataViewSortProfiles {

inline void ConfigureSceneTable(ColorfulDataViewListStore &store,
                                perastage::tables::Id id) {
  using perastage::tables::Sort;
  for (const auto &column : perastage::tables::GetSchema(id).columns) {
    switch (column.sort) {
    case Sort::Default: break;
    case Sort::Integer:
      store.SetColumnSortMode(column.modelIndex, DataViewSort::Mode::Integer);
      break;
    case Sort::Decimal:
      store.SetColumnSortMode(column.modelIndex, DataViewSort::Mode::Decimal);
      break;
    case Sort::NaturalText:
      store.SetColumnSortMode(column.modelIndex, DataViewSort::Mode::NaturalText);
      break;
    }
  }
}

inline void ConfigureFixture(ColorfulDataViewListStore &store) {
  ConfigureSceneTable(store, perastage::tables::Id::Fixtures);
}
inline void ConfigureTruss(ColorfulDataViewListStore &store) {
  ConfigureSceneTable(store, perastage::tables::Id::Trusses);
}
inline void ConfigureSupport(ColorfulDataViewListStore &store) {
  ConfigureSceneTable(store, perastage::tables::Id::Supports);
}
inline void ConfigureSceneObject(ColorfulDataViewListStore &store) {
  ConfigureSceneTable(store, perastage::tables::Id::SceneObjects);
}

// Configures natural sorting for human-readable dictionary identifiers.
inline void ConfigureDictionaries(ColorfulDataViewListStore &fixtureStore,
                                  ColorfulDataViewListStore &trussStore) {
  using FixtureColumn = DictionaryFixtureTableColumns::Column;
  using TrussColumn = DictionaryTrussTableColumns::Column;
  for (const FixtureColumn column :
       {FixtureColumn::Name, FixtureColumn::File, FixtureColumn::Mode})
    fixtureStore.SetColumnSortMode(TableColumnIndices::ToIndex(column),
                                   DataViewSort::Mode::NaturalText);
  for (const TrussColumn column : {TrussColumn::Name, TrussColumn::File})
    trussStore.SetColumnSortMode(TableColumnIndices::ToIndex(column),
                                 DataViewSort::Mode::NaturalText);
}

} // namespace DataViewSortProfiles
