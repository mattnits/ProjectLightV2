# Scene File Format

Scene files use UTF-8 JSON with the `.plscene` extension.

```json
    
{
  "version": 1,
  "entities": [
    {
      "id": "123456789",
      "name": "Cube",
      "parent": null,
      "transform": {
        "translation": [0.0, 0.0, 0.0],
        "rotationDegrees": [0.0, 0.0, 0.0],
        "scale": [1.0, 1.0, 1.0]
      }
    }
  ]
}

```
## Version 1 validation

- `version` must be the integer `1`, and `entities` must be an array.
- Each entity requires `id`, `name`, `parent`, and `transform`.
- IDs must be nonzero decimal strings within the `uint64_t` range and unique within the scene.
- A non-null parent must refer to another entity in the file. An entity cannot parent itself, and parent links cannot form a cycle.
- Each transform field must contain exactly three finite numbers.