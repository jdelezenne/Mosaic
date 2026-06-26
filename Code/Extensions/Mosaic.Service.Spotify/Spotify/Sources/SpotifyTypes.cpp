#include "SpotifyTypes.hpp"

#include "Mosaic/Core/StringUtilities.hpp"

namespace Mosaic::Spotify
{
    String toString(ArtistAlbumsTypeFilter value)
    {
        switch (value)
        {
            case ArtistAlbumsTypeFilter::All:
                return "All";
            case ArtistAlbumsTypeFilter::Album:
                return "Album";
            case ArtistAlbumsTypeFilter::Single:
                return "Single";
            case ArtistAlbumsTypeFilter::Compilation:
                return "Compilation";
        }
        return "";
    }

    String toString(ArtistAlbumsSort value)
    {
        switch (value)
        {
            case ArtistAlbumsSort::ReleaseDate:
                return "Release Date";
            case ArtistAlbumsSort::Name:
                return "Name";
        }
        return "";
    }

    String toString(LibraryKind value)
    {
        switch (value)
        {
            case LibraryKind::Playlists:
                return "Playlists";
            case LibraryKind::Artists:
                return "Artists";
            case LibraryKind::Albums:
                return "Albums";
        }
        return "";
    }

    String toString(SearchKind value)
    {
        switch (value)
        {
            case SearchKind::Artists:
                return "Artists";
            case SearchKind::Albums:
                return "Albums";
            case SearchKind::Tracks:
                return "Songs";
        }
        return "";
    }

    String toString(ViewMode value)
    {
        switch (value)
        {
            case ViewMode::NewReleases:
                return "New Releases";
            case ViewMode::SearchResults:
                return "Search Results";
            case ViewMode::Artist:
                return "Artist";
            case ViewMode::Album:
                return "Album";
            case ViewMode::Track:
                return "Track";
            case ViewMode::Playlist:
                return "Playlist";
        }
        return "";
    }

    bool fromString(StringView str, ArtistAlbumsTypeFilter& result)
    {
        if (StringUtilities::equalsIgnoreCase(str, "All"))
        {
            result = ArtistAlbumsTypeFilter::All;
            return true;
        }

        if (StringUtilities::equalsIgnoreCase(str, "Album"))
        {
            result = ArtistAlbumsTypeFilter::Album;
            return true;
        }

        if (StringUtilities::equalsIgnoreCase(str, "Single"))
        {
            result = ArtistAlbumsTypeFilter::Single;
            return true;
        }

        if (StringUtilities::equalsIgnoreCase(str, "Compilation"))
        {
            result = ArtistAlbumsTypeFilter::Compilation;
            return true;
        }
        return false;
    }

    bool fromString(StringView str, ArtistAlbumsSort& result)
    {
        if (StringUtilities::equalsIgnoreCase(str, "Release Date"))
        {
            result = ArtistAlbumsSort::ReleaseDate;
            return true;
        }

        if (StringUtilities::equalsIgnoreCase(str, "Name"))
        {
            result = ArtistAlbumsSort::Name;
            return true;
        }
        return false;
    }

    bool fromString(StringView str, LibraryKind& result)
    {
        if (StringUtilities::equalsIgnoreCase(str, "Playlists"))
        {
            result = LibraryKind::Playlists;
            return true;
        }

        if (StringUtilities::equalsIgnoreCase(str, "Artists"))
        {
            result = LibraryKind::Artists;
            return true;
        }

        if (StringUtilities::equalsIgnoreCase(str, "Albums"))
        {
            result = LibraryKind::Albums;
            return true;
        }
        return false;
    }

    bool fromString(StringView str, ViewMode& result)
    {
        if (StringUtilities::equalsIgnoreCase(str, "New Releases"))
        {
            result = ViewMode::NewReleases;
            return true;
        }

        if (StringUtilities::equalsIgnoreCase(str, "Search Results"))
        {
            result = ViewMode::SearchResults;
            return true;
        }

        if (StringUtilities::equalsIgnoreCase(str, "Artist"))
        {
            result = ViewMode::Artist;
            return true;
        }

        if (StringUtilities::equalsIgnoreCase(str, "Album"))
        {
            result = ViewMode::Album;
            return true;
        }

        if (StringUtilities::equalsIgnoreCase(str, "Track"))
        {
            result = ViewMode::Track;
            return true;
        }

        if (StringUtilities::equalsIgnoreCase(str, "Playlist"))
        {
            result = ViewMode::Playlist;
            return true;
        }
        return false;
    }

    bool fromString(StringView str, SearchKind& result)
    {
        if (StringUtilities::equalsIgnoreCase(str, "Artists"))
        {
            result = SearchKind::Artists;
            return true;
        }

        if (StringUtilities::equalsIgnoreCase(str, "Albums"))
        {
            result = SearchKind::Albums;
            return true;
        }

        if (StringUtilities::equalsIgnoreCase(str, "Songs"))
        {
            result = SearchKind::Tracks;
            return true;
        }
        return false;
    }
}
