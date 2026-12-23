# Network song library (optional)

The game can also list songs from a web server on your home network. SMB shares are not supported.

1. Put one song folder per song in a directory on the server.
2. Run `python3 tools/nas_index.py /path/to/library` after adding or changing songs. It writes
   `songs.tsv` next to the folders.
3. Serve that directory over plain HTTP, read only, without logins or redirects.
4. In the game open Settings, Songs and storage, choose Change address and type the server's
   address, such as `http://SERVER-IP:8080/music`, using its private IPv4 number.
5. Choose the download space if 1024 MB does not suit your card. The list refreshes by itself.

Downloaded songs stay available offline until space is needed. Plain HTTP offers no protection
against tampering, so use it only on a network you trust.

Limits: 500 songs, 8 files per song, 512 MiB per file, UTF-8 charts.
