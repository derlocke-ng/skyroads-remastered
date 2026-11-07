#!/usr/bin/env python3
"""
SkyRoads Level Map Visualizer
Generates top-down map images for all 31 levels (1 demo + 30 roads).
"""

import struct
import sys
import json
import os

sys.path.insert(0, os.path.dirname(__file__))
from skyroads_extractor import decompress_skyroads

try:
    from PIL import Image, ImageDraw, ImageFont
    HAS_PIL = True
except ImportError:
    HAS_PIL = False
    print("Pillow required: pip install Pillow")
    sys.exit(1)

# Tile type colors for visualization
TILE_COLORS = {
    'empty': (0, 0, 0),           # Black - no floor
    'normal': (128, 128, 128),     # Gray - normal floor
    'sticky': (0, 100, 0),        # Dark green - slows down
    'slippery': (100, 100, 100),  # Dark gray - no friction
    'supplies': (0, 0, 200),      # Blue - refill
    'boost': (0, 200, 0),         # Light green - speed up
    'burning': (200, 0, 0),       # Red - death
}

SPECIAL_BOTTOM_COLORS = {
    3: 'sticky',
    9: 'slippery',
    10: 'supplies',
    11: 'boost',
    13: 'burning',
}

# Height indicators
HEIGHT_COLORS = {
    'full': (255, 200, 0),     # Yellow outline for full-height blocks
    'half': (200, 150, 0),     # Orange outline for half-height blocks
    'tunnel': (150, 0, 150),   # Purple for tunnel
}

LEVEL_NAMES = [
    "Demo Level",
    "Red Heat R1", "Red Heat R2", "Red Heat R3",
    "Electra R1", "Electra R2", "Electra R3",
    "Desert R1", "Desert R2", "Desert R3",
    "Oasis R1", "Oasis R2", "Oasis R3",
    "Corkscrew R1", "Corkscrew R2", "Corkscrew R3",
    "Magnetic R1", "Magnetic R2", "Magnetic R3",
    "Dragonfly R1", "Dragonfly R2", "Dragonfly R3",
    "Firestorm R1", "Firestorm R2", "Firestorm R3",
    "Mystery R1", "Mystery R2", "Mystery R3",
    "Tundra R1", "Tundra R2", "Tundra R3",
]


def parse_tile(value):
    bottom_color = value & 0x0F
    top_color = (value >> 4) & 0x0F
    tunnel = bool(value & 0x1000)
    half_height = bool(value & 0x2000)
    full_height = bool(value & 0x4000)
    
    special = SPECIAL_BOTTOM_COLORS.get(bottom_color, None)
    
    return {
        'raw': value,
        'bottom_color': bottom_color,
        'top_color': top_color,
        'tunnel': tunnel,
        'half_height': half_height,
        'full_height': full_height,
        'has_floor': bottom_color != 0,
        'special': special,
    }


def render_level_map(tiles, palette_rgb, level_name, cell_size=8):
    """Render a top-down map of a level."""
    if not tiles:
        return None
    
    road_width = 7
    num_rows = len(tiles)
    
    # Image dimensions
    legend_height = 60
    label_width = 40
    img_width = label_width + road_width * cell_size + 20
    img_height = legend_height + num_rows * cell_size + 20
    
    img = Image.new('RGB', (img_width, img_height), (20, 20, 30))
    draw = ImageDraw.Draw(img)
    
    # Draw legend
    y_legend = 5
    legend_items = [
        ('Normal', TILE_COLORS['normal']),
        ('Sticky', TILE_COLORS['sticky']),
        ('Slippery', TILE_COLORS['slippery']),
        ('Supplies', TILE_COLORS['supplies']),
        ('Boost', TILE_COLORS['boost']),
        ('Burning', TILE_COLORS['burning']),
    ]
    x_leg = 5
    for name, color in legend_items:
        draw.rectangle([x_leg, y_legend, x_leg + 8, y_legend + 8], fill=color)
        draw.text((x_leg + 10, y_legend - 1), name, fill=(200, 200, 200))
        x_leg += len(name) * 6 + 20
        if x_leg > img_width - 50:
            x_leg = 5
            y_legend += 14
    
    # Height overlays
    y_legend += 16
    draw.rectangle([5, y_legend, 13, y_legend + 8], outline=HEIGHT_COLORS['full'], width=1)
    draw.text((16, y_legend - 1), "Wall", fill=(200, 200, 200))
    draw.rectangle([50, y_legend, 58, y_legend + 8], outline=HEIGHT_COLORS['half'], width=1)
    draw.text((62, y_legend - 1), "Half", fill=(200, 200, 200))
    draw.rectangle([100, y_legend, 108, y_legend + 8], outline=HEIGHT_COLORS['tunnel'], width=1)
    draw.text((112, y_legend - 1), "Tunnel", fill=(200, 200, 200))
    
    # Draw the road map
    start_y = legend_height
    for row_idx, row in enumerate(tiles):
        y = start_y + row_idx * cell_size
        
        # Row number label
        if row_idx % 10 == 0:
            draw.text((2, y), str(row_idx), fill=(120, 120, 120))
        
        for col_idx, tile in enumerate(row):
            x = label_width + col_idx * cell_size
            
            # Base color
            if not tile['has_floor']:
                color = TILE_COLORS['empty']
            elif tile['special']:
                color = TILE_COLORS[tile['special']]
            else:
                # Use palette color if available
                bc = tile['bottom_color']
                if bc > 0 and bc <= len(palette_rgb):
                    # Use the top face palette entry for this color index
                    pal_idx = bc + 1  # palette entries 2-16 for bottom block top faces
                    if pal_idx < len(palette_rgb):
                        color = palette_rgb[pal_idx]
                    else:
                        color = TILE_COLORS['normal']
                else:
                    color = TILE_COLORS['normal']
            
            draw.rectangle([x, y, x + cell_size - 1, y + cell_size - 1], fill=color)
            
            # Height overlay
            if tile['full_height']:
                draw.rectangle([x, y, x + cell_size - 1, y + cell_size - 1], 
                             outline=HEIGHT_COLORS['full'], width=1)
            elif tile['half_height']:
                draw.rectangle([x, y, x + cell_size - 1, y + cell_size - 1],
                             outline=HEIGHT_COLORS['half'], width=1)
            
            if tile['tunnel']:
                # Draw X pattern for tunnel
                draw.line([x, y, x + cell_size - 1, y + cell_size - 1], 
                         fill=HEIGHT_COLORS['tunnel'], width=1)
    
    return img


def main():
    base_dir = os.path.dirname(os.path.dirname(__file__))
    game_dir = os.path.join(base_dir, 'skyroads-dos')
    out_dir = os.path.join(base_dir, 'extracted', 'level_maps')
    os.makedirs(out_dir, exist_ok=True)
    
    roads_file = os.path.join(game_dir, 'ROADS.LZS')
    with open(roads_file, 'rb') as f:
        data = f.read()
    
    # Read level index
    levels = []
    pos = 0
    first_offset = struct.unpack_from('<H', data, 0)[0]
    
    while pos < first_offset:
        offset = struct.unpack_from('<H', data, pos)[0]
        length = struct.unpack_from('<H', data, pos + 2)[0]
        levels.append({'offset': offset, 'decompressed_size': length})
        pos += 4
    
    print(f"Found {len(levels)} levels")
    
    # Parse and render each level
    all_levels_data = []
    
    for i, level in enumerate(levels):
        off = level['offset']
        name = LEVEL_NAMES[i] if i < len(LEVEL_NAMES) else f"Level {i}"
        
        gravity = struct.unpack_from('<H', data, off)[0]
        fuel = struct.unpack_from('<H', data, off + 2)[0]
        oxygen = struct.unpack_from('<H', data, off + 4)[0]
        
        palette = []
        pal_start = off + 6
        for j in range(72):
            idx = pal_start + j * 3
            r = (data[idx] & 0x3F) * 255 // 63
            g = (data[idx + 1] & 0x3F) * 255 // 63
            b = (data[idx + 2] & 0x3F) * 255 // 63
            palette.append((r, g, b))
        
        road_start = pal_start + 216
        road_end = levels[i + 1]['offset'] if i + 1 < len(levels) else len(data)
        compressed_road = data[road_start:road_end]
        
        try:
            road_data = decompress_skyroads(compressed_road, level['decompressed_size'])
        except:
            road_data = b''
        
        tiles = []
        if len(road_data) >= 14:
            num_words = len(road_data) // 2
            for j in range(0, num_words - (num_words % 7), 7):
                row = []
                for k in range(7):
                    tile_val = struct.unpack_from('<H', road_data, (j + k) * 2)[0]
                    row.append(parse_tile(tile_val))
                tiles.append(row)
        
        gravity_display = (gravity - 3) * 100 if gravity >= 4 else gravity
        
        print(f"  {name}: {len(tiles)} rows, gravity={gravity_display}, fuel={fuel}, oxygen={oxygen}")
        
        # Render map
        map_img = render_level_map(tiles, palette, name, cell_size=8)
        if map_img:
            map_img.save(os.path.join(out_dir, f'map_{i:02d}_{name.replace(" ", "_").lower()}.png'))
        
        # Level stats
        total_tiles = len(tiles) * 7
        floor_tiles = sum(1 for row in tiles for t in row if t['has_floor'])
        wall_tiles = sum(1 for row in tiles for t in row if t['full_height'])
        half_tiles = sum(1 for row in tiles for t in row if t['half_height'])
        tunnel_tiles = sum(1 for row in tiles for t in row if t['tunnel'])
        special_counts = {}
        for row in tiles:
            for t in row:
                if t.get('special'):
                    special_counts[t['special']] = special_counts.get(t['special'], 0) + 1
        
        all_levels_data.append({
            'index': i,
            'name': name,
            'gravity': gravity,
            'gravity_display': gravity_display,
            'fuel': fuel,
            'oxygen': oxygen,
            'rows': len(tiles),
            'total_tiles': total_tiles,
            'floor_tiles': floor_tiles,
            'wall_tiles': wall_tiles,
            'half_height_tiles': half_tiles,
            'tunnel_tiles': tunnel_tiles,
            'special_tiles': special_counts,
            'palette_rgb': [list(c) for c in palette],
        })
    
    # Save summary
    with open(os.path.join(out_dir, 'levels_summary.json'), 'w') as f:
        json.dump(all_levels_data, f, indent=2)
    
    # Create a combined overview image with all levels side by side
    print("\nCreating combined overview...")
    create_combined_overview(all_levels_data, out_dir)
    
    print(f"\nAll level maps saved to: {out_dir}")


def create_combined_overview(levels_data, out_dir):
    """Create a single image showing all level maps as a grid."""
    base_dir = os.path.dirname(os.path.dirname(__file__))
    
    # Group by world (3 roads each, skip demo)
    worlds = []
    for world_idx in range(10):
        world = {
            'name': LEVEL_NAMES[1 + world_idx * 3].split(' R')[0],
            'levels': levels_data[1 + world_idx * 3: 1 + (world_idx + 1) * 3]
        }
        worlds.append(world)
    
    # Create combined image
    cell = 4
    max_rows = max(l['rows'] for l in levels_data[1:])  # exclude demo
    col_width = 7 * cell + 30
    header_h = 50
    row_height = max_rows * cell + header_h + 10
    
    cols = 10
    rows_of_worlds = 3
    
    total_w = cols * col_width + 20
    total_h = rows_of_worlds * row_height + 40
    
    img = Image.new('RGB', (total_w, total_h), (15, 15, 25))
    draw = ImageDraw.Draw(img)
    
    for world_idx in range(10):
        x_base = (world_idx % cols) * col_width + 10
        
        for road_idx in range(3):
            level_global_idx = 1 + world_idx * 3 + road_idx
            if level_global_idx >= len(levels_data):
                continue
            
            level = levels_data[level_global_idx]
            y_base = road_idx * row_height + 20
            
            # Title
            draw.text((x_base, y_base), level['name'], fill=(200, 200, 200))
            draw.text((x_base, y_base + 12), 
                      f"G:{level['gravity_display']} F:{level['fuel']} O:{level['oxygen']}",
                      fill=(130, 130, 130))
            draw.text((x_base, y_base + 24), f"{level['rows']} rows",
                      fill=(130, 130, 130))
            
            # Load the map image
            map_path = os.path.join(out_dir, 
                f'map_{level_global_idx:02d}_{level["name"].replace(" ", "_").lower()}.png')
            if os.path.exists(map_path):
                map_img = Image.open(map_path)
                # Just use a small thumbnail in the overview
                thumb_w = 7 * cell
                thumb_h = level['rows'] * cell
                if thumb_h > 0:
                    # Resize map (skip legend)
                    try:
                        cropped = map_img.crop((40, 60, 40 + 7*8, 60 + level['rows']*8))
                        thumb = cropped.resize((thumb_w, min(thumb_h, row_height - header_h - 10)), 
                                              Image.NEAREST)
                        img.paste(thumb, (x_base, y_base + header_h))
                    except:
                        pass
    
    img.save(os.path.join(out_dir, 'all_levels_overview.png'))
    print("  Saved all_levels_overview.png")


if __name__ == '__main__':
    main()
