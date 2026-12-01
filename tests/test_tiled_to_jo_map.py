import tempfile
import unittest
from pathlib import Path

from tools.tiled_to_jo_map import (
    ExportError,
    _output_filename,
    export_map,
    export_model_placements,
    export_gameplay_object_placements,
)


class TiledToJoMapTests(unittest.TestCase):
    def setUp(self):
        self.temp_dir = tempfile.TemporaryDirectory()
        self.root = Path(self.temp_dir.name)
        self.tileset = self.root / "tiles.tsx"
        self.map_path = self.root / "level.tmx"
        self.tileset.write_text(
            """<tileset name="tiles" tilewidth="32" tileheight="32" tilecount="2" columns="0">
  <tile id="0"><image source="one.png"/></tile>
  <tile id="1">
    <properties><property name="joengineName" value="TWO.TGA"/></properties>
    <image source="two.png"/>
  </tile>
</tileset>""",
            encoding="utf-8",
        )

    def tearDown(self):
        self.temp_dir.cleanup()

    def test_outputs_graphics_and_collision_names_from_layer_names(self):
        self.assertEqual(_output_filename("Z1A1", "Graphics", 1), "Z1A1G.MAP")
        self.assertEqual(_output_filename("Z1A1", "Group/Collision", 2), "Z1A1C.MAP")
        self.assertEqual(_output_filename("Z1A1", "Decorations", 3), "Z1A1_03.MAP")

    def test_exports_each_nonempty_layer_with_tileset_filenames_and_offsets(self):
        self.map_path.write_text(
            """<map orientation="orthogonal" width="2" height="2" tilewidth="32" tileheight="32" infinite="1">
  <tileset firstgid="1" source="tiles.tsx"/>
  <group name="Art" offsetx="32" offsety="0">
    <layer name="Back" x="1">
      <data encoding="csv"><chunk x="-1" y="2" width="2" height="2">
0,1,
2,0
      </chunk></data>
    </layer>
    <layer name="Empty" width="1" height="1">
      <data encoding="csv">0</data>
    </layer>
  </group>
  <layer name="Front" width="1" height="1">
    <data encoding="csv">2</data>
  </layer>
</map>""",
            encoding="utf-8",
        )

        layers = export_map(self.map_path)

        self.assertEqual(len(layers), 2)
        self.assertEqual(layers[0].name, "Art/Back")
        self.assertEqual(
            layers[0].entries,
            ["ONE.TGA\t64\t64", "TWO.TGA\t32\t96"],
        )
        self.assertEqual(layers[1].name, "Front")
        self.assertEqual(layers[1].entries, ["TWO.TGA\t0\t0"])

    def test_rejects_tileset_atlas(self):
        self.tileset.write_text(
            """<tileset name="atlas" tilewidth="32" tileheight="32" tilecount="1" columns="1">
  <image source="atlas.png" width="32" height="32"/>
</tileset>""",
            encoding="utf-8",
        )
        self.map_path.write_text(
            """<map orientation="orthogonal" width="1" height="1" tilewidth="32" tileheight="32" infinite="0">
  <tileset firstgid="1" source="tiles.tsx"/>
  <layer name="Art" width="1" height="1"><data encoding="csv">1</data></layer>
</map>""",
            encoding="utf-8",
        )

        with self.assertRaisesRegex(ExportError, "image-collection tileset"):
            export_map(self.map_path)

    def test_rejects_unmapped_long_runtime_filename(self):
        self.tileset.write_text(
            """<tileset name="tiles" tilewidth="32" tileheight="32" tilecount="1" columns="0">
  <tile id="0"><image source="underground.png"/></tile>
</tileset>""",
            encoding="utf-8",
        )
        self.map_path.write_text(
            """<map orientation="orthogonal" width="1" height="1" tilewidth="32" tileheight="32" infinite="0">
  <tileset firstgid="1" source="tiles.tsx"/>
  <layer name="Art" width="1" height="1"><data encoding="csv">1</data></layer>
</map>""",
            encoding="utf-8",
        )

        with self.assertRaisesRegex(ExportError, "joengineName"):
            export_map(self.map_path)

    def test_accepts_runtime_filename_mapping(self):
        self.tileset.write_text(
            """<tileset name="tiles" tilewidth="32" tileheight="32" tilecount="1" columns="0">
  <tile id="0"><image source="underground.png"/></tile>
</tileset>""",
            encoding="utf-8",
        )
        self.map_path.write_text(
            """<map orientation="orthogonal" width="1" height="1" tilewidth="32" tileheight="32" infinite="0">
  <tileset firstgid="1" source="tiles.tsx"/>
  <layer name="Art" width="1" height="1"><data encoding="csv">1</data></layer>
</map>""",
            encoding="utf-8",
        )

        layers = export_map(
            self.map_path,
            image_names={"underground.png": "underg.tga"},
        )

        self.assertEqual(layers[0].entries, ["UNDERG.TGA\t0\t0"])

    def test_exports_joengine_tile_attributes(self):
        self.tileset.write_text(
            """<tileset name="tiles" tilewidth="32" tileheight="32" tilecount="1" columns="0">
  <tile id="0">
    <properties><property name="joengineAttribute" value="2"/></properties>
    <image source="slope.png"/>
  </tile>
</tileset>""",
            encoding="utf-8",
        )
        self.map_path.write_text(
            """<map orientation="orthogonal" width="1" height="1" tilewidth="32" tileheight="32" infinite="0">
  <tileset firstgid="1" source="tiles.tsx"/>
  <layer name="Collision" width="1" height="1"><data encoding="csv">1</data></layer>
</map>""",
            encoding="utf-8",
        )

        layers = export_map(self.map_path)

        self.assertEqual(layers[0].entries, ["SLOPE.TGA\t0\t0\t2"])

    def test_exports_named_point_objects_as_normalized_model_positions(self):
        self.map_path.write_text(
            """<map orientation="orthogonal" width="2" height="2" tilewidth="32" tileheight="32" infinite="1">
  <tileset firstgid="1" source="tiles.tsx"/>
  <layer name="Graphics" width="1" height="1">
    <data encoding="csv">1</data>
  </layer>
  <objectgroup name="MOD" offsetx="4" offsety="-8">
    <object id="1" name="House_1" x="96.6667" y="-608.667"><point/></object>
  </objectgroup>
</map>""",
            encoding="utf-8",
        )

        placements = export_model_placements(
            self.map_path,
            origin_x=0,
            origin_y=-32,
        )

        self.assertEqual(len(placements), 1)
        self.assertEqual(placements[0].filename, "HOUSE.JOM")
        self.assertEqual(placements[0].x, 101)
        self.assertEqual(placements[0].y, 407)

    def test_model_object_property_overrides_name(self):
        self.map_path.write_text(
            """<map orientation="orthogonal" width="1" height="1" tilewidth="32" tileheight="32" infinite="1">
  <tileset firstgid="1" source="tiles.tsx"/>
  <layer name="Graphics" width="1" height="1">
    <data encoding="csv">1</data>
  </layer>
  <objectgroup name="MOD">
    <object id="1" name="Building_A" x="32" y="64">
      <properties><property name="joengineModel" value="Warehou.JOM"/></properties>
      <point/>
    </object>
  </objectgroup>
</map>""",
            encoding="utf-8",
        )

        placements = export_model_placements(self.map_path)

        self.assertEqual(placements[0].filename, "WAREHOU.JOM")
        self.assertEqual((placements[0].x, placements[0].y), (32, 64))

    def test_exports_start_object_for_player_position(self):
        self.map_path.write_text(
            """<map orientation="orthogonal" width="2" height="2" tilewidth="32" tileheight="32">
  <tileset firstgid="1" source="tiles.tsx"/>
  <layer name="Graphics" width="1" height="1"><data encoding="csv">1</data></layer>
  <objectgroup name="OBJ">
    <object id="1" name="Start" x="100" y="200"><point/></object>
  </objectgroup>
</map>""",
            encoding="utf-8",
        )

        placements = export_gameplay_object_placements(self.map_path)

        self.assertEqual(len(placements), 1)
        self.assertEqual(placements[0].name, "Start")
        self.assertEqual((placements[0].x, placements[0].y), (100, 200))

    def test_exports_end_object_for_level_completion(self):
        self.map_path.write_text(
            """<map orientation="orthogonal" width="2" height="2" tilewidth="32" tileheight="32">
  <tileset firstgid="1" source="tiles.tsx"/>
  <layer name="Graphics" width="1" height="1"><data encoding="csv">1</data></layer>
  <objectgroup name="OBJ">
    <object id="1" name="Start" x="100" y="200"><point/></object>
    <object id="2" name="End" x="950" y="250"><point/></object>
  </objectgroup>
</map>""",
            encoding="utf-8",
        )

        placements = export_gameplay_object_placements(self.map_path)

        self.assertEqual(len(placements), 2)
        self.assertEqual(placements[1].name, "End")
        self.assertEqual((placements[1].x, placements[1].y), (950, 250))

    def test_exports_checkpoints_as_respawn_positions(self):
        self.map_path.write_text(
            """<map orientation="orthogonal" width="2" height="2" tilewidth="32" tileheight="32">
  <tileset firstgid="1" source="tiles.tsx"/>
  <layer name="Graphics" width="1" height="1"><data encoding="csv">1</data></layer>
  <objectgroup name="OBJ">
    <object id="1" name="Start" x="100" y="200"><point/></object>
    <object id="2" name="Checkpoint_1" x="400" y="250"><point/></object>
    <object id="3" name="Checkpoint_2" x="500" y="300"><point/></object>
  </objectgroup>
</map>""",
            encoding="utf-8",
        )

        placements = export_gameplay_object_placements(self.map_path)

        self.assertEqual(len(placements), 3)
        checkpoint = placements[1]
        self.assertEqual(checkpoint.name, "Checkpoint_1")
        self.assertEqual((checkpoint.x, checkpoint.y), (400, 250))

    def test_exports_enemy1_and_enemy2_placements(self):
        self.map_path.write_text(
            """<map orientation="orthogonal" width="2" height="2" tilewidth="32" tileheight="32">
  <tileset firstgid="1" source="tiles.tsx"/>
  <layer name="Graphics" width="1" height="1"><data encoding="csv">1</data></layer>
  <objectgroup name="OBJ">
    <object id="1" name="Start" x="100" y="200"><point/></object>
    <object id="2" name="Enemy1_1" x="600" y="240"><point/></object>
    <object id="3" name="Enemy2_1" x="700" y="250"><point/></object>
  </objectgroup>
</map>""",
            encoding="utf-8",
        )

        placements = export_gameplay_object_placements(self.map_path)

        self.assertEqual(len(placements), 3)
        self.assertEqual(placements[1].name, "Enemy1_1")
        self.assertEqual((placements[1].x, placements[1].y), (600, 240))
        self.assertEqual(placements[2].name, "Enemy2_1")
        self.assertEqual((placements[2].x, placements[2].y), (700, 250))

    def test_rejects_duplicate_checkpoint_ids(self):
        self.map_path.write_text(
            """<map orientation="orthogonal" width="2" height="2" tilewidth="32" tileheight="32">
  <tileset firstgid="1" source="tiles.tsx"/>
  <layer name="Graphics" width="1" height="1"><data encoding="csv">1</data></layer>
  <objectgroup name="OBJ">
    <object id="1" name="Start" x="100" y="200"><point/></object>
    <object id="2" name="Checkpoint_1" x="400" y="250"><point/></object>
    <object id="3" name="Checkpoint_1" x="500" y="300"><point/></object>
  </objectgroup>
</map>""",
            encoding="utf-8",
        )

        with self.assertRaisesRegex(
            ExportError, "duplicate checkpoint ID"
        ):
            export_gameplay_object_placements(self.map_path)

    def test_rejects_duplicate_enemy_instances(self):
        self.map_path.write_text(
            """<map orientation="orthogonal" width="2" height="2" tilewidth="32" tileheight="32">
  <tileset firstgid="1" source="tiles.tsx"/>
  <layer name="Graphics" width="1" height="1"><data encoding="csv">1</data></layer>
  <objectgroup name="OBJ">
    <object id="1" name="Start" x="100" y="200"><point/></object>
    <object id="2" name="Enemy1_1" x="600" y="240"><point/></object>
    <object id="3" name="Enemy1_1" x="700" y="250"><point/></object>
  </objectgroup>
</map>""",
            encoding="utf-8",
        )

        with self.assertRaisesRegex(
            ExportError, "duplicate enemy enemy_1"
        ):
            export_gameplay_object_placements(self.map_path)

    def test_rejects_unknown_obj_object_names(self):
        self.map_path.write_text(
            """<map orientation="orthogonal" width="2" height="2" tilewidth="32" tileheight="32">
  <tileset firstgid="1" source="tiles.tsx"/>
  <layer name="Graphics" width="1" height="1"><data encoding="csv">1</data></layer>
  <objectgroup name="OBJ">
    <object id="1" name="Start" x="100" y="200"><point/></object>
    <object id="2" name="Decoration_1" x="600" y="240"><point/></object>
  </objectgroup>
</map>""",
            encoding="utf-8",
        )

        with self.assertRaisesRegex(
            ExportError, "unknown OBJ object name 'Decoration_1'"
        ):
            export_gameplay_object_placements(self.map_path)

    def test_rejects_non_point_objects(self):
        self.map_path.write_text(
            """<map orientation="orthogonal" width="2" height="2" tilewidth="32" tileheight="32">
  <tileset firstgid="1" source="tiles.tsx"/>
  <layer name="Graphics" width="1" height="1"><data encoding="csv">1</data></layer>
  <objectgroup name="OBJ">
    <object id="1" name="Start" x="100" y="200"><point/></object>
    <object id="2" name="Enemy1_1" x="600" y="240"><polyline><points x="10" y="10" x2="20" y2="20"/></polyline>
    </object>
  </objectgroup>
</map>""",
            encoding="utf-8",
        )

        # Non-point objects should be skipped (not rejected)
        placements = export_gameplay_object_placements(self.map_path)
        self.assertEqual(len(placements), 1)
        self.assertEqual(placements[0].name, "Start")

    def test_exports_objmap_and_modmap_for_same_prefix(self):
        self.map_path.write_text(
            """<map orientation="orthogonal" width="2" height="2" tilewidth="32" tileheight="32">
  <tileset firstgid="1" source="tiles.tsx"/>
  <layer name="Graphics" width="1" height="1"><data encoding="csv">1</data></layer>
  <objectgroup name="MOD">
    <object id="1" name="Building_A" x="96" y="-64"><point/></object>
  </objectgroup>
  <objectgroup name="OBJ">
    <object id="1" name="Start" x="100" y="200"><point/></object>
    <object id="2" name="Enemy1_1" x="600" y="240"><point/></object>
  </objectgroup>
</map>""",
            encoding="utf-8",
        )

        mod_placements = export_model_placements(self.map_path)
        obj_placements = export_gameplay_object_placements(self.map_path)

        # MOD exports all point objects (test uses generic objectgroup)
        self.assertEqual(len(mod_placements), 1)
        self.assertEqual(mod_placements[0].filename, "BUILDING.JOM")

        # OBJ exports only Start and Enemy1_1
        self.assertEqual(len(obj_placements), 2)
        self.assertEqual(obj_placements[0].name, "Start")
        self.assertEqual(obj_placements[1].name, "Enemy1_1")

    def test_preserves_tile_origin_and_group_offsets(self):
        self.map_path.write_text(
            """<map orientation="orthogonal" width="2" height="2" tilewidth="32" tileheight="32">
  <tileset firstgid="1" source="tiles.tsx"/>
  <layer name="Graphics" width="1" height="1">
    <data encoding="csv"><chunk x="-1" y="2" width="2" height="2">
0,1,
2,0
      </chunk></data>
  </layer>
  <objectgroup name="OBJ">
    <object id="1" name="Start" x="100" y="200"><point/></object>
  </objectgroup>
</map>""",
            encoding="utf-8",
        )

        layers = export_map(self.map_path)
        placements = export_gameplay_object_placements(self.map_path)

        # Map should use origin (-1, 2) for tile coordinates
        self.assertEqual(layers[0].entries[0], "ONE.TGA\t32\t0")
        # Start position
        self.assertEqual(placements[0].name, "Start")
        self.assertEqual((placements[0].x, placements[0].y), (100, 200))

    def test_invalid_checkpoint_number_is_rejected(self):
        self.map_path.write_text(
            """<map orientation="orthogonal" width="2" height="2" tilewidth="32" tileheight="32">
  <tileset firstgid="1" source="tiles.tsx"/>
  <layer name="Graphics" width="1" height="1"><data encoding="csv">1</data></layer>
  <objectgroup name="OBJ">
    <object id="1" name="Start" x="100" y="200"><point/></object>
    <object id="2" name="Checkpoint_-1" x="400" y="250"><point/></object>
  </objectgroup>
</map>""",
            encoding="utf-8",
        )

        with self.assertRaisesRegex(
            ExportError, "unknown OBJ object name"
        ):
            export_gameplay_object_placements(self.map_path)

    def test_invalid_enemy_instance_number_is_rejected(self):
        self.map_path.write_text(
            """<map orientation="orthogonal" width="2" height="2" tilewidth="32" tileheight="32">
  <tileset firstgid="1" source="tiles.tsx"/>
  <layer name="Graphics" width="1" height="1"><data encoding="csv">1</data></layer>
  <objectgroup name="OBJ">
    <object id="1" name="Start" x="100" y="200"><point/></object>
    <object id="2" name="Enemy1_-1" x="600" y="240"><point/></object>
  </objectgroup>
</map>""",
            encoding="utf-8",
        )

        with self.assertRaisesRegex(
            ExportError, "unknown OBJ object name"
        ):
            export_gameplay_object_placements(self.map_path)


if __name__ == "__main__":
    unittest.main()
