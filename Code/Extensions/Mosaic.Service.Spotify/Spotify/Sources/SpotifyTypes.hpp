#pragma once

#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic::Spotify
{
    enum class ArtistAlbumsTypeFilter
    {
        All,
        Album,
        Single,
        Compilation,
    };

    enum class ArtistAlbumsSort
    {
        ReleaseDate,
        Name,
    };

    enum class LibraryKind
    {
        Playlists,
        Artists,
        Albums,
    };

    enum class ViewMode
    {
        NewReleases,
        SearchResults,
        Artist,
        Album,
        Track,
        Playlist,
    };

    enum class SearchKind
    {
        Artists,
        Albums,
        Tracks,
    };

    String toString(ArtistAlbumsTypeFilter value);
    bool parseArtistAlbumsType(StringView str, ArtistAlbumsTypeFilter& result);

    String toString(ArtistAlbumsSort value);
    bool fromString(StringView str, ArtistAlbumsSort& result);

    String toString(LibraryKind value);
    bool fromString(StringView str, LibraryKind& result);

    String toString(ViewMode value);
    bool fromString(StringView str, ViewMode& result);

    String toString(SearchKind value);
    bool fromString(StringView str, SearchKind& result);
}
