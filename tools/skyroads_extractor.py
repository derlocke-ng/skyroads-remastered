#!/usr/bin/env python3
"""
SkyRoads Asset Extractor & Analyzer
====================================
Extracts and analyzes all assets from the DOS game SkyRoads (1993).

Based on reverse engineering documentation from:
- https://moddingwiki.shikadi.net/wiki/SkyRoads
- https://moddingwiki.shikadi.net/wiki/SkyRoads_compression
- https://moddingwiki.shikadi.net/wiki/SkyRoads_Image_Format
- https://moddingwiki.shikadi.net/wiki/SkyRoads_level_format

Credits: Tahg (compression RE), Malvineous (image format RE), 
         Wolfy & KeenRush (level format RE)
"""

import struct
import os
import sys
import json
from pathlib import Path

# Try to import PIL for image output
try:
    from PIL import Image
    HAS_PIL = True
except ImportError:
    HAS_PIL = False
    print("WARNING: Pillow not installed. Images will be saved as raw data only.")
    print("Install with: pip install Pillow\n")


# =============================================================================
# SkyRoads LZSS Decompression
# =============================================================================

class BitReader:
    """Reads individual bits from a byte stream (big-endian bit order)."""
    
    def __init__(self, data, offset=0):
        self.data = data
        self.byte_pos = offset
        self.bit_pos = 7  # MSB first (big-endian bit order)
    
    def read_bit(self):
        if self.byte_pos >= len(self.data):
            return 0
        # Bits within each byte are reversed (LSB read first from storage)
        # But the wiki says data is big-endian (MSB first)
        # The MATLAB code flips bits: bytes(4:end) = bin2dec(fliplr(dec2bin(bytes(4:end))))
        # This means the stored bits are reversed within each byte
        bit = (self.data[self.byte_pos] >> (7 - self.bit_pos)) & 1
        self.bit_pos -= 1
        if self.bit_pos < 0:
            self.bit_pos = 7
            self.byte_pos += 1
        return bit
    
    def read_bits(self, n):
        """Read n bits as big-endian value."""
        val = 0
        for _ in range(n):
            val = (val << 1) | self.read_bit()
        return val
    
    def has_data(self):
        return self.byte_pos < len(self.data)


def flip_bits_in_byte(b):
    """Reverse bit order within a byte."""
    result = 0
    for i in range(8):
        if b & (1 << i):
            result |= (1 << (7 - i))
    return result


def decompress_skyroads(data, expected_size=None, *, return_consumed=False):
    """
    Decompress SkyRoads LZSS compressed data.
    
    Format:
    - 3 header bytes: width1, width2, width3
    - Compressed bitstream (bits reversed within each byte)
    
    Algorithm:
    - Bit 0: short backreference (width2 bits dist, width1 bits count)
    - Bit 10: long backreference (width3 bits dist + offset, width1 bits count)
    - Bit 11: literal byte (8 bits)
    """
    if len(data) < 3:
        return (b'', len(data)) if return_consumed else b''
    
    width1 = data[0]  # count field width
    width2 = data[1]  # short dist field width
    width3 = data[2]  # long dist extra bits
    
    # Flip bits within each compressed byte (skip 3 header bytes)
    flipped = bytearray(data[:3])
    for b in data[3:]:
        flipped.append(flip_bits_in_byte(b))
    
    reader = BitReader(flipped, 3)
    output = bytearray()
    
    max_size = expected_size if expected_size else len(data) * 20  # safety limit
    
    while reader.has_data() and len(output) < max_size:
        bit = reader.read_bit()
        
        if bit == 0:
            # Short backreference
            dist = reader.read_bits(width2) + 2
            count = reader.read_bits(width1) + 2
            
            if dist > len(output):
                break
            
            for i in range(count):
                output.append(output[len(output) - dist])
        else:
            bit2 = reader.read_bit()
            if bit2 == 0:
                # Long backreference
                dist = reader.read_bits(width3) + (1 << width2) + 2
                count = reader.read_bits(width1) + 2
                
                if dist > len(output):
                    break
                
                for i in range(count):
                    output.append(output[len(output) - dist])
            else:
                # Literal byte
                byte_val = reader.read_bits(8)
                output.append(byte_val)
        
        if expected_size and len(output) >= expected_size:
            break
    
    if return_consumed:
        # TREKDAT concatenates eight independently byte-aligned streams.
        return bytes(output), reader.byte_pos + (reader.bit_pos != 7)
    return bytes(output)


# =============================================================================
# SkyRoads Image Format Parser
# =============================================================================

def parse_image_file(filepath):
    """
    Parse a SkyRoads image file (CMAP + PICT format).
    
    Structure:
    - char[4] "CMAP"
    - UINT8 palCount
    - UINT8[palCount * 3] RGB palette (6-bit VGA values)
    - UINT8[palCount * 2] unknown palette data
    - optional padding
    - char[4] "PICT"
    - UINT16LE unknown (always 0)
    - UINT16LE height
    - UINT16LE width
    - compressed image data
    """
    with open(filepath, 'rb') as f:
        data = f.read()
    
    results = []
    offset = 0
    
    while offset < len(data):
        # Look for CMAP marker
        cmap_pos = data.find(b'CMAP', offset)
        if cmap_pos == -1:
            # Also look for ANIM marker
            anim_pos = data.find(b'ANIM', offset)
            if anim_pos != -1:
                offset = anim_pos + 4
                # Skip ANIM-specific data, look for CMAP after
                cmap_pos = data.find(b'CMAP', offset)
                if cmap_pos == -1:
                    break
            else:
                break
        
        offset = cmap_pos
        
        if data[offset:offset+4] != b'CMAP':
            break
        
        pal_count = data[offset + 4]
        pal_start = offset + 5
        
        # Read RGB palette (6-bit VGA values, 0-63)
        palette = []
        for i in range(pal_count):
            idx = pal_start + i * 3
            if idx + 2 < len(data):
                r = data[idx] & 0x3F
                g = data[idx + 1] & 0x3F
                b = data[idx + 2] & 0x3F
                # Convert 6-bit to 8-bit
                palette.append((r * 255 // 63, g * 255 // 63, b * 255 // 63))
        
        # Skip palette RGB data
        after_palette = pal_start + pal_count * 3
        
        # Skip unknown palette data (palCount * 2 bytes)
        after_unknown = after_palette + pal_count * 2
        
        # Look for PICT marker (may have padding)
        pict_pos = data.find(b'PICT', after_palette)
        if pict_pos == -1 or pict_pos > after_unknown + 16:
            # No PICT found nearby, this might be a non-image CMAP
            offset = after_palette
            results.append({
                'type': 'palette_only',
                'palette': palette,
                'pal_count': pal_count,
                'offset': cmap_pos,
            })
            continue
        
        # Parse PICT header
        p = pict_pos + 4
        unknown = struct.unpack_from('<H', data, p)[0]
        height = struct.unpack_from('<H', data, p + 2)[0]
        width = struct.unpack_from('<H', data, p + 4)[0]
        
        # Compressed data follows
        compressed_start = p + 6
        
        # Find next CMAP or end of file to determine compressed data extent
        next_cmap = data.find(b'CMAP', compressed_start)
        next_anim = data.find(b'ANIM', compressed_start)
        
        end = len(data)
        if next_cmap != -1:
            end = min(end, next_cmap)
        if next_anim != -1:
            end = min(end, next_anim)
        
        compressed_data = data[compressed_start:end]
        expected_size = width * height
        
        try:
            pixels = decompress_skyroads(compressed_data, expected_size)
        except Exception as e:
            pixels = b''
            print(f"  Decompression error: {e}")
        
        results.append({
            'type': 'image',
            'palette': palette,
            'pal_count': pal_count,
            'width': width,
            'height': height,
            'pixels': pixels,
            'offset': cmap_pos,
            'compressed_size': len(compressed_data),
            'decompressed_size': len(pixels),
            'expected_size': expected_size,
        })
        
        offset = end
    
    return results


def save_image(img_data, palette, width, height, filepath):
    """Save raw pixel data as a PNG image using the given palette."""
    if not HAS_PIL:
        # Save raw data
        with open(filepath.replace('.png', '.raw'), 'wb') as f:
            f.write(img_data)
        return False
    
    if len(img_data) < width * height:
        # Pad with zeros
        img_data = img_data + b'\x00' * (width * height - len(img_data))
    
    img = Image.new('RGB', (width, height))
    pixels = img.load()
    
    # Build full 256-color palette (fill missing with black)
    full_palette = [(0, 0, 0)] * 256
    for i, color in enumerate(palette):
        if i < 256:
            full_palette[i] = color
    
    for y in range(height):
        for x in range(width):
            idx = y * width + x
            if idx < len(img_data):
                color_idx = img_data[idx]
                if color_idx < 256:
                    pixels[x, y] = full_palette[color_idx]
    
    img.save(filepath)
    return True


# =============================================================================
# SkyRoads Level Format Parser
# =============================================================================

def parse_level_file(filepath):
    """
    Parse ROADS.LZS - the level data file.
    
    Structure:
    - Header: pairs of (UINT16LE offset, UINT16LE decompressed_size) until first level offset
    - Level data: each level has gravity, fuel, oxygen, 72-entry palette, compressed road data
    """
    with open(filepath, 'rb') as f:
        data = f.read()
    
    # Read level index - pairs of (offset, decompressed_size)
    levels = []
    pos = 0
    
    # Read first entry to know where header ends
    first_offset = struct.unpack_from('<H', data, 0)[0]
    
    while pos < first_offset:
        offset = struct.unpack_from('<H', data, pos)[0]
        length = struct.unpack_from('<H', data, pos + 2)[0]
        levels.append({'offset': offset, 'decompressed_size': length})
        pos += 4
    
    num_levels = len(levels)
    
    # Parse each level
    for i, level in enumerate(levels):
        off = level['offset']
        
        # Level header
        gravity = struct.unpack_from('<H', data, off)[0]
        fuel = struct.unpack_from('<H', data, off + 2)[0]
        oxygen = struct.unpack_from('<H', data, off + 4)[0]
        
        # 72-entry VGA palette (72 * 3 = 216 bytes)
        palette = []
        pal_start = off + 6
        for j in range(72):
            idx = pal_start + j * 3
            r = data[idx] & 0x3F
            g = data[idx + 1] & 0x3F
            b = data[idx + 2] & 0x3F
            palette.append((r * 255 // 63, g * 255 // 63, b * 255 // 63))
        
        # Compressed road data
        road_start = pal_start + 216
        
        # Determine end of this level's data
        if i + 1 < num_levels:
            road_end = levels[i + 1]['offset']
        else:
            road_end = len(data)
        
        compressed_road = data[road_start:road_end]
        expected_decompressed = level['decompressed_size']
        
        try:
            road_data = decompress_skyroads(compressed_road, expected_decompressed)
        except Exception as e:
            road_data = b''
            print(f"  Level {i} decompression error: {e}")
        
        # Parse road tiles (7 UINT16LE values per row)
        tiles = []
        if len(road_data) >= 2:
            num_tiles = len(road_data) // 2
            for j in range(0, num_tiles - (num_tiles % 7), 7):
                row = []
                for k in range(7):
                    tile_val = struct.unpack_from('<H', road_data, (j + k) * 2)[0]
                    row.append(parse_tile(tile_val))
                tiles.append(row)
        
        level['gravity'] = gravity
        level['fuel'] = fuel
        level['oxygen'] = oxygen
        level['palette'] = palette
        level['road_data_raw'] = road_data
        level['tiles'] = tiles
        level['num_rows'] = len(tiles)
        level['compressed_size'] = len(compressed_road)
    
    return levels


def parse_tile(value):
    """
    Parse a 16-bit tile value.
    
    Bit layout (ModdingWiki; verified on all 4,655 tiles of ROADS.LZS —
    bits 11-15 are never set, see native/re/NOTES.md):
    - Bits 0-3: Bottom block colour (0 = no bottom block)
    - Bits 4-7: Top block colour (0 = default color)
    - Bit 8: Tunnel (round pipe)
    - Bit 9: Half-height top block
    - Bit 10: Full-height top block
    - Bits 11-15: Unused
    """
    bottom_color = value & 0x0F
    top_color = (value >> 4) & 0x0F
    tunnel = bool(value & 0x0100)
    half_height = bool(value & 0x0200)
    full_height = bool(value & 0x0400)
    
    tile = {
        'raw': value,
        'bottom_color': bottom_color,
        'top_color': top_color,
        'tunnel': tunnel,
        'half_height': half_height,
        'full_height': full_height,
        'has_floor': bottom_color != 0,
    }
    
    # Determine special tile type based on palette index
    SPECIAL_TILES = {
        3: 'sticky',
        9: 'slippery',
        10: 'supplies',
        11: 'boost',
        13: 'burning',
    }
    
    if bottom_color in SPECIAL_TILES:
        tile['special'] = SPECIAL_TILES[bottom_color]
    
    return tile


# =============================================================================
# SkyRoads Config Parser
# =============================================================================

def parse_config(filepath):
    """Parse SKYROADS.CFG - game save/config file (66 bytes)."""
    with open(filepath, 'rb') as f:
        data = f.read()
    
    config = {
        'raw_hex': data.hex(),
        'size': len(data),
        'bytes': list(data),
    }
    
    # First two bytes seem to be settings
    # Byte 0-1: possibly sound/music settings (0x10, 0x02 seen)
    # Bytes 2-5: unknown
    # Byte 6: possibly input device (0x01 = keyboard?)
    # Rest: level completion flags (30 levels = 30 bytes would fit)
    
    if len(data) >= 2:
        config['setting1'] = struct.unpack_from('<H', data, 0)[0]
    
    # The remaining bytes likely track level completion
    # 10 worlds × 3 roads = 30 levels
    completion = []
    for i in range(min(30, len(data) - 6)):
        completion.append(data[6 + i])
    config['level_completion'] = completion
    
    return config


# =============================================================================
# TREKDAT Parser
# =============================================================================

def parse_trekdat(filepath):
    """
    Parse TREKDAT.LZS - contains level metadata/trek data.
    This file appears to use the SkyRoads compression directly
    (no CMAP/PICT wrapper).
    """
    with open(filepath, 'rb') as f:
        data = f.read()
    
    # Try decompression
    try:
        decompressed = decompress_skyroads(data, len(data) * 10)
        return {
            'compressed_size': len(data),
            'decompressed_size': len(decompressed),
            'data': decompressed,
        }
    except Exception as e:
        return {
            'compressed_size': len(data),
            'error': str(e),
            'header_bytes': list(data[:16]),
        }


# =============================================================================
# DAT File Parsers (FUL_DISP, OXY_DISP, SPEED)
# =============================================================================

def parse_display_dat(filepath, name):
    """
    Parse dashboard display data files.
    These appear to contain lookup tables for gauge displays.
    
    Structure appears to be:
    - Header: 10 UINT16LE offsets (one per world/difficulty)
    - Data blocks: encoded gauge display patterns
    """
    with open(filepath, 'rb') as f:
        data = f.read()
    
    result = {
        'name': name,
        'size': len(data),
    }
    
    # Read initial offsets
    offsets = []
    pos = 0
    while pos < min(20, len(data)):
        val = struct.unpack_from('<H', data, pos)[0]
        offsets.append(val)
        pos += 2
        if val == 0 and pos > 4:
            break
    
    result['offsets'] = offsets
    
    # Parse data entries between offsets
    entries = []
    for i, off in enumerate(offsets):
        if off >= len(data):
            continue
        # Each entry appears to start with some header bytes then display data
        entry_data = []
        p = off
        while p < len(data) and (i + 1 >= len(offsets) or p < offsets[i + 1] if i + 1 < len(offsets) and offsets[i+1] > off else p < len(data)):
            entry_data.append(data[p])
            p += 1
            if len(entry_data) > 200:
                break
        entries.append({
            'offset': off,
            'size': len(entry_data),
        })
    
    result['num_entries'] = len(entries)
    result['entries'] = entries
    
    return result


# =============================================================================
# Sound File Parser
# =============================================================================

def parse_sound_file(filepath, name):
    """
    Parse SND files (INTRO.SND, SFX.SND).
    SFX.SND appears to be raw 8-bit unsigned PCM audio.
    """
    with open(filepath, 'rb') as f:
        data = f.read()
    
    result = {
        'name': name,
        'size': len(data),
        'header_bytes': list(data[:32]),
    }
    
    if name == 'SFX.SND':
        # Appears to be raw 8-bit PCM - center value ~128 (0x80)
        # Check by looking at value distribution around 0x80
        center_count = sum(1 for b in data if 0x70 <= b <= 0x90)
        result['appears_pcm'] = center_count > len(data) * 0.1
        result['format_guess'] = '8-bit unsigned PCM'
        result['likely_sample_rate'] = '11025 Hz (typical DOS)'
        
        # Try to detect individual sound effects by looking for silence (0x80)
        silence_runs = []
        run_start = None
        for i, b in enumerate(data):
            if b == 0x80 or b == 0x00:
                if run_start is None:
                    run_start = i
            else:
                if run_start is not None and i - run_start > 50:
                    silence_runs.append((run_start, i))
                run_start = None
        result['silence_boundaries'] = silence_runs[:20]
        
    elif name == 'INTRO.SND':
        # INTRO.SND has a different structure - check header
        # First bytes: 0x80 0x80 0x81 0x83... looks like PCM too
        result['format_guess'] = '8-bit unsigned PCM (intro music/sound)'
        result['likely_sample_rate'] = '11025 Hz'
    
    return result


# =============================================================================
# DEMO.REC Parser
# =============================================================================

def parse_demo(filepath):
    """Parse DEMO.REC - recorded demo playback data."""
    with open(filepath, 'rb') as f:
        data = f.read()
    
    result = {
        'size': len(data),
        'header_bytes': list(data[:32]),
    }
    
    # The demo file likely stores input events with timestamps
    # Format might be: frame/tick count + key state pairs
    # First few bytes might indicate which level to play
    
    # Look at the structure
    # Bytes appear to have a repeating pattern
    entries = []
    pos = 0
    while pos + 1 < len(data) and len(entries) < 50:
        entries.append({
            'offset': pos,
            'byte1': data[pos],
            'byte2': data[pos + 1] if pos + 1 < len(data) else None,
        })
        pos += 2
    
    result['sample_entries'] = entries
    result['format_guess'] = 'Input recording (key states per frame)'
    
    return result


# =============================================================================
# PCX Parser
# =============================================================================

def parse_pcx(filepath, output_path):
    """Parse LOGO.PCX and extract as PNG."""
    if HAS_PIL:
        try:
            img = Image.open(filepath)
            img.save(output_path)
            return {
                'width': img.width,
                'height': img.height,
                'mode': img.mode,
                'saved_to': output_path,
            }
        except Exception as e:
            return {'error': str(e)}
    else:
        with open(filepath, 'rb') as f:
            data = f.read()
        # PCX header
        manufacturer = data[0]
        version = data[1]
        encoding = data[2]
        bpp = data[3]
        xmin, ymin, xmax, ymax = struct.unpack_from('<HHHH', data, 4)
        hdpi, vdpi = struct.unpack_from('<HH', data, 12)
        
        return {
            'manufacturer': manufacturer,
            'version': version,
            'encoding': encoding,
            'bpp': bpp,
            'width': xmax - xmin + 1,
            'height': ymax - ymin + 1,
            'dpi': (hdpi, vdpi),
        }


# =============================================================================
# MUZAX Parser
# =============================================================================

def parse_muzax(filepath):
    """
    Parse MUZAX.LZS - music data.
    This contains AdLib OPL2 music data.
    """
    with open(filepath, 'rb') as f:
        data = f.read()
    
    result = {
        'size': len(data),
        'has_cmap': data[:4] == b'CMAP',
    }
    
    # MUZAX starts with CMAP - it has palette + compressed data
    # But this is actually music data, not image data
    # The CMAP might just be a container format reuse
    
    if data[:4] == b'CMAP':
        pal_count = data[4]
        result['pal_count'] = pal_count
        
        # After palette, look for compressed data
        after_pal = 5 + pal_count * 3 + pal_count * 2
        
        # Check if there's a PICT marker
        pict_pos = data.find(b'PICT', 5)
        result['has_pict'] = pict_pos != -1
        if pict_pos != -1:
            result['pict_offset'] = pict_pos
    
    # The music is likely in a custom format for AdLib/OPL2
    # Let's analyze the data structure
    result['header_bytes'] = list(data[:64])
    result['format_guess'] = 'Custom AdLib OPL2 music format with CMAP container'
    
    return result


# =============================================================================
# ANIM Parser  
# =============================================================================

def parse_anim(filepath):
    """
    Parse ANIM.LZS - animation data.
    Starts with "ANIM" marker followed by embedded CMAP-based frames.
    """
    with open(filepath, 'rb') as f:
        data = f.read()
    
    result = {
        'size': len(data),
        'magic': data[:4].decode('ascii', errors='replace'),
    }
    
    # Count CMAP sections (each might be a frame)
    cmap_positions = []
    pos = 0
    while True:
        pos = data.find(b'CMAP', pos)
        if pos == -1:
            break
        cmap_positions.append(pos)
        pos += 4
    
    result['num_cmap_sections'] = len(cmap_positions)
    result['cmap_offsets'] = cmap_positions
    
    # Count PICT sections
    pict_positions = []
    pos = 0
    while True:
        pos = data.find(b'PICT', pos)
        if pos == -1:
            break
        pict_positions.append(pos)
        pos += 4
    
    result['num_pict_sections'] = len(pict_positions)
    result['pict_offsets'] = pict_positions
    
    # ANIM header bytes after "ANIM"
    anim_header = data[4:8]
    result['anim_header'] = list(anim_header)
    
    return result


# =============================================================================
# Main Extraction Pipeline
# =============================================================================

def extract_all(game_dir, output_dir):
    """Extract and analyze all SkyRoads game assets."""
    
    game_path = Path(game_dir)
    out_path = Path(output_dir)
    out_path.mkdir(parents=True, exist_ok=True)
    
    report = {
        'game': 'SkyRoads',
        'developer': 'BlueMoon Software',
        'publisher': 'Creative Dimensions',
        'year': 1993,
        'platform': 'DOS',
        'files': {},
    }
    
    # =========================================================================
    # 1. PCX Logo
    # =========================================================================
    print("=" * 60)
    print("EXTRACTING: LOGO.PCX")
    print("=" * 60)
    
    logo_path = game_path / 'LOGO.PCX'
    if logo_path.exists():
        (out_path / 'logo').mkdir(exist_ok=True)
        result = parse_pcx(str(logo_path), str(out_path / 'logo' / 'logo.png'))
        report['files']['LOGO.PCX'] = result
        print(f"  Logo: {result.get('width', '?')}x{result.get('height', '?')}")
    
    # =========================================================================
    # 2. World Background Images (WORLD0-9)
    # =========================================================================
    print("\n" + "=" * 60)
    print("EXTRACTING: WORLD BACKGROUNDS (WORLD0-9)")
    print("=" * 60)
    
    (out_path / 'worlds').mkdir(exist_ok=True)
    
    for i in range(10):
        world_file = game_path / f'WORLD{i}.LZS'
        if world_file.exists():
            print(f"\n  Processing WORLD{i}.LZS ({world_file.stat().st_size} bytes)...")
            images = parse_image_file(str(world_file))
            
            world_info = {
                'file_size': world_file.stat().st_size,
                'num_images': len(images),
                'images': [],
            }
            
            for j, img in enumerate(images):
                img_info = {
                    'type': img['type'],
                    'pal_count': img['pal_count'],
                    'offset': img['offset'],
                }
                
                if img['type'] == 'image':
                    img_info['width'] = img['width']
                    img_info['height'] = img['height']
                    img_info['compressed_size'] = img['compressed_size']
                    img_info['decompressed_size'] = img['decompressed_size']
                    img_info['expected_size'] = img['expected_size']
                    
                    if len(img['pixels']) > 0:
                        fname = f'world{i}_img{j}.png'
                        success = save_image(
                            img['pixels'], img['palette'],
                            img['width'], img['height'],
                            str(out_path / 'worlds' / fname)
                        )
                        img_info['saved_as'] = fname
                        print(f"    Image {j}: {img['width']}x{img['height']}, "
                              f"palette={img['pal_count']} colors, "
                              f"decompressed={img['decompressed_size']} bytes")
                
                # Save palette as JSON
                img_info['palette'] = [list(c) for c in img['palette']]
                world_info['images'].append(img_info)
            
            report['files'][f'WORLD{i}.LZS'] = world_info
    
    # =========================================================================
    # 3. Menu Graphics
    # =========================================================================
    print("\n" + "=" * 60)
    print("EXTRACTING: MENU GRAPHICS")
    print("=" * 60)
    
    (out_path / 'menus').mkdir(exist_ok=True)
    
    menu_files = ['MAINMENU.LZS', 'GOMENU.LZS', 'HELPMENU.LZS', 'SETMENU.LZS']
    for menu_file in menu_files:
        fpath = game_path / menu_file
        if fpath.exists():
            print(f"\n  Processing {menu_file} ({fpath.stat().st_size} bytes)...")
            images = parse_image_file(str(fpath))
            
            file_info = {
                'file_size': fpath.stat().st_size,
                'num_images': len(images),
                'images': [],
            }
            
            for j, img in enumerate(images):
                img_info = {
                    'type': img['type'],
                    'pal_count': img['pal_count'],
                }
                
                if img['type'] == 'image':
                    img_info['width'] = img['width']
                    img_info['height'] = img['height']
                    img_info['decompressed_size'] = img['decompressed_size']
                    
                    if len(img['pixels']) > 0:
                        base = menu_file.replace('.LZS', '').lower()
                        fname = f'{base}_img{j}.png'
                        save_image(
                            img['pixels'], img['palette'],
                            img['width'], img['height'],
                            str(out_path / 'menus' / fname)
                        )
                        img_info['saved_as'] = fname
                        print(f"    Image {j}: {img['width']}x{img['height']}, "
                              f"palette={img['pal_count']} colors")
                
                img_info['palette'] = [list(c) for c in img['palette']]
                file_info['images'].append(img_info)
            
            report['files'][menu_file] = file_info
    
    # =========================================================================
    # 4. Car/Ship Graphics
    # =========================================================================
    print("\n" + "=" * 60)
    print("EXTRACTING: CAR/SHIP GRAPHICS")
    print("=" * 60)
    
    (out_path / 'cars').mkdir(exist_ok=True)
    
    cars_file = game_path / 'CARS.LZS'
    if cars_file.exists():
        print(f"  Processing CARS.LZS ({cars_file.stat().st_size} bytes)...")
        images = parse_image_file(str(cars_file))
        
        file_info = {
            'file_size': cars_file.stat().st_size,
            'num_images': len(images),
            'images': [],
        }
        
        for j, img in enumerate(images):
            img_info = {
                'type': img['type'],
                'pal_count': img['pal_count'],
            }
            
            if img['type'] == 'image':
                img_info['width'] = img['width']
                img_info['height'] = img['height']
                
                if len(img['pixels']) > 0:
                    fname = f'car_img{j}.png'
                    save_image(
                        img['pixels'], img['palette'],
                        img['width'], img['height'],
                        str(out_path / 'cars' / fname)
                    )
                    img_info['saved_as'] = fname
                    print(f"    Image {j}: {img['width']}x{img['height']}")
            
            img_info['palette'] = [list(c) for c in img['palette']]
            file_info['images'].append(img_info)
        
        report['files']['CARS.LZS'] = file_info
    
    # =========================================================================
    # 5. Dashboard Graphics
    # =========================================================================
    print("\n" + "=" * 60)
    print("EXTRACTING: DASHBOARD GRAPHICS")
    print("=" * 60)
    
    (out_path / 'dashboard').mkdir(exist_ok=True)
    
    dashbrd_file = game_path / 'DASHBRD.LZS'
    if dashbrd_file.exists():
        print(f"  Processing DASHBRD.LZS ({dashbrd_file.stat().st_size} bytes)...")
        images = parse_image_file(str(dashbrd_file))
        
        file_info = {
            'file_size': dashbrd_file.stat().st_size,
            'num_images': len(images),
            'images': [],
        }
        
        for j, img in enumerate(images):
            img_info = {
                'type': img['type'],
                'pal_count': img['pal_count'],
            }
            
            if img['type'] == 'image':
                img_info['width'] = img['width']
                img_info['height'] = img['height']
                
                if len(img['pixels']) > 0:
                    fname = f'dashboard_img{j}.png'
                    save_image(
                        img['pixels'], img['palette'],
                        img['width'], img['height'],
                        str(out_path / 'dashboard' / fname)
                    )
                    img_info['saved_as'] = fname
                    print(f"    Image {j}: {img['width']}x{img['height']}")
            
            img_info['palette'] = [list(c) for c in img['palette']]
            file_info['images'].append(img_info)
        
        report['files']['DASHBRD.LZS'] = file_info
    
    # =========================================================================
    # 6. Intro Graphics
    # =========================================================================
    print("\n" + "=" * 60)
    print("EXTRACTING: INTRO GRAPHICS")
    print("=" * 60)
    
    (out_path / 'intro').mkdir(exist_ok=True)
    
    intro_file = game_path / 'INTRO.LZS'
    if intro_file.exists():
        print(f"  Processing INTRO.LZS ({intro_file.stat().st_size} bytes)...")
        images = parse_image_file(str(intro_file))
        
        file_info = {
            'file_size': intro_file.stat().st_size,
            'num_images': len(images),
            'images': [],
        }
        
        for j, img in enumerate(images):
            img_info = {
                'type': img['type'],
                'pal_count': img['pal_count'],
            }
            
            if img['type'] == 'image':
                img_info['width'] = img['width']
                img_info['height'] = img['height']
                
                if len(img['pixels']) > 0:
                    fname = f'intro_img{j}.png'
                    save_image(
                        img['pixels'], img['palette'],
                        img['width'], img['height'],
                        str(out_path / 'intro' / fname)
                    )
                    img_info['saved_as'] = fname
                    print(f"    Image {j}: {img['width']}x{img['height']}")
            
            img_info['palette'] = [list(c) for c in img['palette']]
            file_info['images'].append(img_info)
        
        report['files']['INTRO.LZS'] = file_info
    
    # =========================================================================
    # 7. Animation Data
    # =========================================================================
    print("\n" + "=" * 60)
    print("EXTRACTING: ANIMATION DATA")
    print("=" * 60)
    
    (out_path / 'animations').mkdir(exist_ok=True)
    
    anim_file = game_path / 'ANIM.LZS'
    if anim_file.exists():
        print(f"  Processing ANIM.LZS ({anim_file.stat().st_size} bytes)...")
        anim_info = parse_anim(str(anim_file))
        
        # Also try to extract individual frames
        images = parse_image_file(str(anim_file))
        anim_info['extracted_images'] = len(images)
        
        for j, img in enumerate(images):
            if img['type'] == 'image' and len(img.get('pixels', b'')) > 0:
                fname = f'anim_frame{j}.png'
                save_image(
                    img['pixels'], img['palette'],
                    img['width'], img['height'],
                    str(out_path / 'animations' / fname)
                )
                print(f"    Frame {j}: {img['width']}x{img['height']}")
        
        report['files']['ANIM.LZS'] = anim_info
    
    # =========================================================================
    # 8. Level Data (ROADS.LZS)
    # =========================================================================
    print("\n" + "=" * 60)
    print("EXTRACTING: LEVEL DATA (ROADS.LZS)")
    print("=" * 60)
    
    (out_path / 'levels').mkdir(exist_ok=True)
    
    roads_file = game_path / 'ROADS.LZS'
    if roads_file.exists():
        print(f"  Processing ROADS.LZS ({roads_file.stat().st_size} bytes)...")
        levels = parse_level_file(str(roads_file))
        
        # Level names from the game
        level_names = [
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
        
        levels_info = {
            'file_size': roads_file.stat().st_size,
            'num_levels': len(levels),
            'levels': [],
        }
        
        for i, level in enumerate(levels):
            name = level_names[i] if i < len(level_names) else f"Level {i}"
            
            level_info = {
                'index': i,
                'name': name,
                'gravity': level.get('gravity', 0),
                'fuel': level.get('fuel', 0),
                'oxygen': level.get('oxygen', 0),
                'num_rows': level.get('num_rows', 0),
                'compressed_size': level.get('compressed_size', 0),
                'decompressed_size': level['decompressed_size'],
            }
            
            # Convert gravity to display value
            gravity_val = level.get('gravity', 0)
            if gravity_val >= 4:
                level_info['gravity_display'] = (gravity_val - 3) * 100
            
            # Save level map data as JSON
            if level.get('tiles'):
                tiles_export = []
                for row in level['tiles']:
                    row_export = []
                    for tile in row:
                        row_export.append({
                            'raw': tile['raw'],
                            'floor': tile['has_floor'],
                            'bottom_color': tile['bottom_color'],
                            'top_color': tile['top_color'],
                            'tunnel': tile['tunnel'],
                            'half_height': tile['half_height'],
                            'full_height': tile['full_height'],
                            'special': tile.get('special', None),
                        })
                    tiles_export.append(row_export)
                
                level_json = {
                    'name': name,
                    'gravity': level.get('gravity', 0),
                    'fuel': level.get('fuel', 0),
                    'oxygen': level.get('oxygen', 0),
                    'palette': [list(c) for c in level.get('palette', [])],
                    'tiles': tiles_export,
                }
                
                with open(out_path / 'levels' / f'level_{i:02d}_{name.replace(" ", "_").lower()}.json', 'w') as f:
                    json.dump(level_json, f, indent=2)
            
            print(f"    {name}: gravity={level_info.get('gravity_display', '?')}, "
                  f"fuel={level_info['fuel']}, oxygen={level_info['oxygen']}, "
                  f"rows={level_info['num_rows']}")
            
            levels_info['levels'].append(level_info)
        
        report['files']['ROADS.LZS'] = levels_info
    
    # =========================================================================
    # 9. TREKDAT
    # =========================================================================
    print("\n" + "=" * 60)
    print("ANALYZING: TREKDAT.LZS")
    print("=" * 60)
    
    trekdat_file = game_path / 'TREKDAT.LZS'
    if trekdat_file.exists():
        print(f"  Processing TREKDAT.LZS ({trekdat_file.stat().st_size} bytes)...")
        trekdat = parse_trekdat(str(trekdat_file))
        report['files']['TREKDAT.LZS'] = {
            'file_size': trekdat_file.stat().st_size,
            'compressed_size': trekdat.get('compressed_size', 0),
            'decompressed_size': trekdat.get('decompressed_size', 0),
            'format_guess': 'Level/trek metadata (possibly road textures or extended level data)',
        }
        
        if 'data' in trekdat and len(trekdat['data']) > 0:
            (out_path / 'trekdat').mkdir(exist_ok=True)
            with open(out_path / 'trekdat' / 'trekdat_raw.bin', 'wb') as f:
                f.write(trekdat['data'])
            print(f"    Decompressed: {trekdat['decompressed_size']} bytes")
        else:
            print(f"    Could not decompress (may use different format)")
            print(f"    Header: {trekdat.get('header_bytes', [])}")
    
    # =========================================================================
    # 10. Sound Files
    # =========================================================================
    print("\n" + "=" * 60)
    print("ANALYZING: SOUND FILES")
    print("=" * 60)
    
    (out_path / 'sounds').mkdir(exist_ok=True)
    
    for snd_name in ['INTRO.SND', 'SFX.SND']:
        snd_file = game_path / snd_name
        if snd_file.exists():
            print(f"\n  Processing {snd_name} ({snd_file.stat().st_size} bytes)...")
            snd_info = parse_sound_file(str(snd_file), snd_name)
            report['files'][snd_name] = snd_info
            
            # Save as .raw PCM
            import shutil
            shutil.copy2(str(snd_file), str(out_path / 'sounds' / snd_name.replace('.SND', '.raw')))
            print(f"    Format: {snd_info.get('format_guess', 'unknown')}")
            print(f"    Size: {snd_info['size']} bytes")
            
            # Also try saving as WAV (8-bit unsigned PCM, 11025 Hz mono)
            try:
                import wave
                with open(str(snd_file), 'rb') as f:
                    raw_data = f.read()
                
                wav_path = str(out_path / 'sounds' / snd_name.replace('.SND', '.wav'))
                with wave.open(wav_path, 'wb') as wav:
                    wav.setnchannels(1)
                    wav.setsampwidth(1)
                    wav.setframerate(11025)
                    wav.writeframes(raw_data)
                print(f"    Saved as WAV (11025 Hz, 8-bit, mono)")
            except Exception as e:
                print(f"    WAV conversion error: {e}")
    
    # =========================================================================
    # 11. Music (MUZAX.LZS)
    # =========================================================================
    print("\n" + "=" * 60)
    print("ANALYZING: MUSIC (MUZAX.LZS)")
    print("=" * 60)
    
    muzax_file = game_path / 'MUZAX.LZS'
    if muzax_file.exists():
        print(f"  Processing MUZAX.LZS ({muzax_file.stat().st_size} bytes)...")
        muzax = parse_muzax(str(muzax_file))
        report['files']['MUZAX.LZS'] = muzax
        print(f"    Has CMAP: {muzax['has_cmap']}")
        print(f"    Format: {muzax['format_guess']}")
    
    # =========================================================================
    # 12. Config & Demo
    # =========================================================================
    print("\n" + "=" * 60)
    print("ANALYZING: CONFIG & DEMO FILES")
    print("=" * 60)
    
    cfg_file = game_path / 'SKYROADS.CFG'
    if cfg_file.exists():
        config = parse_config(str(cfg_file))
        report['files']['SKYROADS.CFG'] = config
        print(f"  Config: {config['size']} bytes")
    
    demo_file = game_path / 'DEMO.REC'
    if demo_file.exists():
        demo = parse_demo(str(demo_file))
        report['files']['DEMO.REC'] = demo
        print(f"  Demo: {demo['size']} bytes")
    
    # =========================================================================
    # 13. Dashboard DAT files
    # =========================================================================
    print("\n" + "=" * 60)
    print("ANALYZING: DASHBOARD DAT FILES")
    print("=" * 60)
    
    for dat_name in ['FUL_DISP.DAT', 'OXY_DISP.DAT', 'SPEED.DAT']:
        dat_file = game_path / dat_name
        if dat_file.exists():
            dat_info = parse_display_dat(str(dat_file), dat_name)
            report['files'][dat_name] = dat_info
            print(f"  {dat_name}: {dat_info['size']} bytes, {dat_info['num_entries']} entries")
    
    # =========================================================================
    # 14. Executable Analysis
    # =========================================================================
    print("\n" + "=" * 60)
    print("ANALYZING: EXECUTABLE")
    print("=" * 60)
    
    exe_file = game_path / 'SKYROADS.EXE'
    if exe_file.exists():
        with open(str(exe_file), 'rb') as f:
            exe_data = f.read()
        
        exe_info = {
            'size': len(exe_data),
            'magic': exe_data[:2].hex(),
            'format': 'MZ DOS Executable',
        }
        
        # MZ header
        if exe_data[:2] == b'MZ':
            last_page_size = struct.unpack_from('<H', exe_data, 2)[0]
            num_pages = struct.unpack_from('<H', exe_data, 4)[0]
            header_size_para = struct.unpack_from('<H', exe_data, 8)[0]
            exe_info['pages'] = num_pages
            exe_info['header_paragraphs'] = header_size_para
            exe_info['code_start_offset'] = header_size_para * 16
        
        # Look for interesting strings in the executable
        strings_found = []
        current_str = b''
        for b in exe_data:
            if 32 <= b < 127:
                current_str += bytes([b])
            else:
                if len(current_str) >= 4:
                    strings_found.append(current_str.decode('ascii', errors='replace'))
                current_str = b''
        
        # Filter interesting strings
        interesting = [s for s in strings_found if any(keyword in s.lower() for keyword in 
                       ['sky', 'road', 'level', 'menu', 'sound', 'music', 'key', 'jump',
                        'fuel', 'oxygen', 'speed', 'game', 'score', 'world', 'blue',
                        'creative', 'copyright', 'error', 'memory', 'vga', 'ega',
                        '.lzs', '.snd', '.dat', '.pcx', '.cfg', '.rec', '.exe',
                        'adlib', 'blaster', 'joystick', 'mouse', 'keyboard'])]
        
        exe_info['interesting_strings'] = list(set(interesting))[:100]
        
        report['files']['SKYROADS.EXE'] = exe_info
        print(f"  EXE: {exe_info['size']} bytes, {exe_info['format']}")
        print(f"  Interesting strings found: {len(exe_info['interesting_strings'])}")
        for s in sorted(exe_info['interesting_strings'])[:30]:
            print(f"    '{s}'")
    
    # =========================================================================
    # Save full report
    # =========================================================================
    print("\n" + "=" * 60)
    print("SAVING REPORT")
    print("=" * 60)
    
    # Remove non-serializable data
    def clean_for_json(obj):
        if isinstance(obj, dict):
            return {k: clean_for_json(v) for k, v in obj.items() 
                    if not isinstance(v, (bytes, bytearray))}
        elif isinstance(obj, list):
            return [clean_for_json(item) for item in obj]
        elif isinstance(obj, (bytes, bytearray)):
            return None
        return obj
    
    clean_report = clean_for_json(report)
    
    with open(out_path / 'extraction_report.json', 'w') as f:
        json.dump(clean_report, f, indent=2)
    
    print(f"\n  Report saved to: {out_path / 'extraction_report.json'}")
    print(f"  Output directory: {out_path}")
    
    return report


if __name__ == '__main__':
    game_dir = sys.argv[1] if len(sys.argv) > 1 else 'skyroads-dos'
    output_dir = sys.argv[2] if len(sys.argv) > 2 else 'extracted'
    
    # Make paths absolute
    base = Path(__file__).parent.parent
    game_dir = base / game_dir
    output_dir = base / output_dir
    
    print("SkyRoads Asset Extractor")
    print(f"Game directory: {game_dir}")
    print(f"Output directory: {output_dir}")
    print()
    
    extract_all(str(game_dir), str(output_dir))
