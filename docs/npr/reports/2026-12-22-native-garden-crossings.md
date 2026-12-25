# Garden crossings: a continuous route and visible limits

A composable signed static instance opens the two west approaches from the
main street to the existing garden terrace. Only the two strips of missing
road support are added, as a separate Jolt body. The caps and wall are visible
geometry and use the same triangles for collision; there is no invisible
block across either crossing. Original center, terrace and station assets
are retained. Recast uses the combined collision triangles.

```sh
python native/tools/author_garden_support.py <station-root> <new-root>
```

Configure the native test with the before and after `fate.project.json` as
`FATE_NATIVE_GARDEN_CONTROL` and `FATE_NATIVE_GARDEN_TRAVERSABLE`. Build
`fate_native_station_crossing_test` and run
`ctest -R 'fate_native_(station|garden)_crossing$' --output-on-failure`.
The garden case checks both directed crossing loops at fixed 60 Hz, predictable
failure before the road strips were installed, a Recast/Jolt round trip in
each direction, physical stopping at the painted caps from the street and
terrace, lack of a path past the caps, unchanged center trace and station
movement. The two geometry partitions from the station test must be a strict
prefix of the new partitions; the third body must stay in its west footprint.

This milestone opens the approaches and the existing terrace, not the
interiors or the entire street's exterior. An offscreen visible-cap comparison
does not establish art quality, hardware GPU performance or desktop acceptance.
