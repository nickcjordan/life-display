# image2cpp Troubleshooting Guide

## Problem: Generated Code is All 0x00 (Blank Icon)

When image2cpp generates byte arrays with all `0x00` values, it means the tool interpreted your image as completely blank/white.

### Common Causes & Solutions

### 1. **Image Colors are Inverted**
**Problem**: Your icon has a white background with black artwork, but image2cpp needs the opposite.

**Solution**: Check the **"Invert image colors"** checkbox in image2cpp settings.

- If your icon is: **Black icon on white background** → CHECK "Invert image colors"
- If your icon is: **White icon on black background** → UNCHECK "Invert image colors"

Look at the **preview** on the right side of image2cpp - it should show your icon clearly visible, not blank.

---

### 2. **Wrong Brightness/Threshold Setting**
**Problem**: The threshold is set too high or too low, making everything white or black.

**Solution**: Adjust the **"Brightness / Threshold"** slider while watching the preview.

- **Start at 128** (middle)
- Move slider left/right until the preview shows your icon clearly
- The preview should show black pixels where your icon is

**Example**:
- Threshold too low (0-50): Everything becomes black
- Threshold too high (200-255): Everything becomes white
- Just right (100-150): Icon visible with clean edges

---

### 3. **Image File is Actually Blank**
**Problem**: The image file you uploaded might be blank or corrupted.

**Solution**:
1. Open the image in an image viewer (Windows Photos, Paint, etc.)
2. Verify you can see the actual icon artwork
3. If it's blank, download a different icon file

**Where to get good weather icons**:
- https://erikflowers.github.io/weather-icons/ (recommended)
- https://feathericons.com/ (search: sun, cloud, rain, etc.)
- https://materialdesignicons.com/ (search: weather)

---

### 4. **Image is Too Small/Large**
**Problem**: Image doesn't fit in the 64x64 canvas properly.

**Solution**:
- Set **Canvas size** to exactly `64 x 64`
- Enable **"Scaling"** → Select "Scale to fit, keeping aspect ratio"
- Enable **"Center horizontally"** and **"Center vertically"**

---

### 5. **Wrong Image Format or Transparency**
**Problem**: PNG files with transparency might cause issues.

**Solution**:
1. Save/convert your icon to **JPG** (no transparency)
2. Or use **PNG** with white background (no transparent background)
3. Make sure the image is **high contrast** (pure black and pure white)

---

## Step-by-Step Checklist

Follow these steps in order:

### Before Uploading to image2cpp:

1. ✅ **Verify image file**:
   - Open the icon in Paint/Photo viewer
   - Can you see the icon artwork clearly?
   - Is it high contrast (black & white)?

2. ✅ **Check image properties**:
   - Right-click file → Properties → Details
   - Dimensions should be reasonable (32x32 to 256x256 works)
   - Format: PNG or JPG

### In image2cpp:

3. ✅ **Upload the image**:
   - Click "Choose File" and select your icon
   - Wait for preview to appear

4. ✅ **Check the preview** (MOST IMPORTANT):
   - Look at the black/white preview on the right side
   - **Can you see your icon clearly?**
   - If not, adjust settings below

5. ✅ **Configure settings**:
   ```
   Canvas size:
   - Width: 64
   - Height: 64

   Background color: White

   ☑ Invert image colors (TRY CHECKING THIS!)

   Brightness / Threshold: 128 (adjust while watching preview)

   Scaling:
   ☑ Scale to fit, keeping aspect ratio

   Center:
   ☑ Horizontally
   ☑ Vertically

   Code output format:
   - Select: Arduino code (NOT Plain bytes)

   Draw mode:
   - Select: Horizontal - 1 bit per pixel
   ```

6. ✅ **Watch the preview change**:
   - As you adjust threshold, the preview updates
   - Find the setting where your icon is clearly visible
   - Preview should show: Black icon on white background

7. ✅ **Generate code**:
   - Click "Generate code"
   - Check the output - you should see varied hex values
   - Good: `0xFF, 0x00, 0x3C, 0x81, ...` (mixed values)
   - Bad: `0x00, 0x00, 0x00, 0x00, ...` (all zeros)

---

## Quick Test: Using a Sample Icon

Try this with a known-good icon first:

1. **Download a simple test icon**:
   - Go to: https://www.svgrepo.com/svg/13656/sun
   - Download the sun SVG icon
   - Or use any simple black & white icon you have

2. **Convert SVG to PNG** (if needed):
   - Open in browser
   - Right-click → "Save image as" → Choose PNG format
   - Or use an online converter: https://cloudconvert.com/svg-to-png

3. **Try in image2cpp**:
   - Upload the PNG
   - Check "Invert image colors"
   - Adjust threshold until preview looks good
   - Generate code

If this works, your process is correct - use it for all weather icons!

---

## Example: What You Should See

### Good Preview (Correct):
```
Preview shows:
████████████████████
██            ██  ██
██   ████   █      █
██  ██████  ██    ██
```
Icon is visible with black pixels

### Bad Preview (All White):
```
Preview shows:




```
Everything is white - CHECK "Invert image colors"!

---

## Still Not Working?

### Option 1: Try a Different Icon Source
Some icon files are better formatted than others:

**Best sources** (known to work well):
- Weather Icons font: https://erikflowers.github.io/weather-icons/
  - Download individual SVGs
  - Or use the full icon font package

**What to look for**:
- High contrast (pure black & white)
- Simple, clean designs (not photorealistic)
- No gradients or anti-aliasing

### Option 2: Pre-process Your Image
Use a simple image editor to prepare the icon:

1. **Open in Paint/GIMP/Photoshop**
2. **Resize** to 64x64 pixels
3. **Convert to pure black & white**:
   - Image → Mode → Threshold
   - Adjust until icon is clean black on white
4. **Save as PNG** (no transparency)
5. **Upload to image2cpp**

### Option 3: Share Your Image
If you're still stuck:
- Try uploading your icon file
- I can help diagnose what's wrong with it
- Or I can provide you with known-good icon files

---

## Quick Reference Card

**Most common fix**: ☑ Check "Invert image colors"

**Settings to use every time**:
```
Canvas: 64 x 64
Background: White
Invert: ☑ (usually YES)
Threshold: 128 (adjust as needed)
Scale: ☑ to fit
Center: ☑ both
Output: Arduino code
Draw mode: Horizontal - 1 bit per pixel
```

**Key indicator**: Watch the preview! It should show your icon clearly.

---

## Success Checklist

Before you click "Generate code":

- [ ] Preview shows my icon clearly (not blank)
- [ ] Icon is black on white background in preview
- [ ] Canvas is set to 64x64
- [ ] Output format is "Arduino code"
- [ ] Draw mode is "Horizontal - 1 bit per pixel"

If all checked → Generate code should work! ✅

---

## Need Help?

If you're still getting all zeros:
1. Take a screenshot of your image2cpp settings AND the preview
2. Or share the icon image file you're trying to convert
3. I can help identify the exact issue
