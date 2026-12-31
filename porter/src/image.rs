//! A Windows program file: its sections and functions.
use std::path::Path;

pub struct Section {
    pub name: String,
    pub rva: u32,
    pub size: u32,
    pub raw: u32,
    pub raw_size: u32,
}

pub struct Image {
    data: memmap2::Mmap,
    pub base: u64,
    pub sections: Vec<Section>,
    /// Start and end of every function in the unwind table, sorted.
    pub functions: Vec<(u32, u32)>,
    /// When it was built and how big it is in memory: which game this is exactly.
    pub stamp: (u32, u32),
}

fn u16_at(d: &[u8], o: usize) -> Option<u16> {
    Some(u16::from_le_bytes(d.get(o..o + 2)?.try_into().ok()?))
}
fn u32_at(d: &[u8], o: usize) -> Option<u32> {
    Some(u32::from_le_bytes(d.get(o..o + 4)?.try_into().ok()?))
}

impl Image {
    pub fn open(path: &Path) -> Result<Self, String> {
        let file = std::fs::File::open(path).map_err(|e| format!("{}: {e}", path.display()))?;
        // Read-only view. The game file is not changed while the game is installed and idle.
        let data = unsafe { memmap2::Mmap::map(&file) }.map_err(|e| format!("{}: {e}", path.display()))?;
        Self::parse(data).ok_or_else(|| format!("{} is not a 64-bit Windows program", path.display()))
    }

    fn parse(data: memmap2::Mmap) -> Option<Self> {
        let d = &data[..];
        let pe = u32_at(d, 0x3C)? as usize;
        if d.get(pe..pe + 4)? != b"PE\0\0" || u16_at(d, pe + 4)? != 0x8664 {
            return None;
        }
        let count = u16_at(d, pe + 6)? as usize;
        let opt = u16_at(d, pe + 20)? as usize;
        let base = u64::from_le_bytes(d.get(pe + 24 + 24..pe + 24 + 32)?.try_into().ok()?);
        let (pdata, pdata_size) = (u32_at(d, pe + 24 + 136)?, u32_at(d, pe + 24 + 140)?);
        let mut sections = Vec::new();
        for i in 0..count {
            let o = pe + 24 + opt + 40 * i;
            let name = d.get(o..o + 8)?;
            sections.push(Section {
                name: String::from_utf8_lossy(name).trim_end_matches('\0').to_owned(),
                size: u32_at(d, o + 8)?,
                rva: u32_at(d, o + 12)?,
                raw_size: u32_at(d, o + 16)?,
                raw: u32_at(d, o + 20)?,
            });
        }
        let mut image = Image { base, sections, functions: Vec::new(), stamp: (u32_at(d, pe + 8)?, u32_at(d, pe + 80)?), data };
        let table = image.read(pdata, pdata_size as usize)?.to_vec();
        for e in table.chunks_exact(12) {
            let (start, end) = (u32_at(e, 0)?, u32_at(e, 4)?);
            if start != 0 && end > start {
                image.functions.push((start, end));
            }
        }
        image.functions.sort_unstable();
        image.functions.dedup_by_key(|f| f.0);
        (!image.functions.is_empty()).then_some(image)
    }

    /// The version in the program file's own details, such as 1.26.71.1. A Preview shown as 1.27.22 says 1.27.0.22 there.
    pub fn file_version(&self) -> Option<[u32; 4]> {
        let s = self.sections.iter().find(|s| s.name == ".rsrc")?;
        let data = self.read_up_to(s.rva, s.raw_size as usize);
        let at = data.windows(4).step_by(4).position(|w| w == [0xBD, 0x04, 0xEF, 0xFE])? * 4;
        let (high, low) = (u32_at(data, at + 8)?, u32_at(data, at + 12)?);
        Some([high >> 16, high & 0xFFFF, low >> 16, low & 0xFFFF])
    }

    fn section(&self, rva: u32) -> Option<&Section> {
        self.sections.iter().find(|s| rva >= s.rva && rva - s.rva < s.size.max(s.raw_size))
    }

    pub fn offset(&self, rva: u32) -> Option<usize> {
        let s = self.section(rva)?;
        (rva - s.rva < s.raw_size).then(|| (s.raw + (rva - s.rva)) as usize)
    }

    pub fn read(&self, rva: u32, len: usize) -> Option<&[u8]> {
        let s = self.section(rva)?;
        let at = (rva - s.rva) as usize;
        if at + len > s.raw_size as usize {
            return None;
        }
        self.data.get(s.raw as usize + at..s.raw as usize + at + len)
    }

    /// From this address to the end of what the file holds of its section, at most `max` bytes.
    pub fn read_up_to(&self, rva: u32, max: usize) -> &[u8] {
        let Some(s) = self.section(rva) else { return &[] };
        let left = (s.raw_size as usize).saturating_sub((rva - s.rva) as usize);
        self.read(rva, left.min(max)).unwrap_or(&[])
    }

    /// A pointer stored in the file, as an address relative to the start of the program.
    pub fn pointer(&self, rva: u32) -> Option<u32> {
        let p = u64::from_le_bytes(self.read(rva, 8)?.try_into().ok()?);
        u32::try_from(p.checked_sub(self.base)?).ok()
    }

    pub fn is_code(&self, rva: u32) -> bool {
        self.section(rva).is_some_and(|s| s.name == ".text")
    }

    /// The function in the unwind table that holds this address.
    pub fn function_at(&self, rva: u32) -> Option<(u32, u32)> {
        let i = self.functions.partition_point(|f| f.0 <= rva).checked_sub(1)?;
        (rva < self.functions[i].1).then_some(self.functions[i])
    }
}
