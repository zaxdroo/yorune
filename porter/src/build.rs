//! Fills the values found in another version of the game into the client.
use crate::find::Found;
use crate::port::Port;
use std::collections::BTreeSet;

/// "1.26.7101.0" is shown by the game as 26.71.
pub fn shown_version(v: &str) -> Option<(u32, u32)> {
    let mut parts = v.split('.').skip(1);
    let (major, minor) = (parts.next()?.parse().ok()?, parts.next()?);
    // the last two digits count small fixes
    let minor = if minor.len() > 2 { minor.get(..minor.len() - 2)? } else { minor };
    Some((major, minor.parse().ok()?))
}

pub struct Built {
    pub client: Vec<u8>,
    /// modules that had to be switched off
    pub off: Vec<String>,
    /// (what, why) for everything that was not found
    pub missing: Vec<(String, &'static str)>,
    pub found: usize,
    /// values worked out from their neighbours
    pub guessed: usize,
    /// values that are different from the version the client was built for
    pub moved: usize,
}

/// Things the whole client needs that were not found: no client can be made.
pub struct Refused(pub Vec<(String, &'static str)>);

/// `version` is the game's own, such as 26.72.
pub fn build(client: &[u8], port: &Port, found: &Found, version: (u32, u32)) -> Result<Built, Refused> {
    let mut why: Vec<Option<&'static str>> =
        found.values.iter().zip(&found.reasons).map(|(v, r)| v.is_none().then_some(*r)).collect();
    // The same for values that are no use without another one.
    for (i, w) in port.wants.iter().enumerate() {
        if let Some(r) = w.needs.and_then(|n| why[n as usize]) {
            why[i] = Some(r);
        }
    }
    // A one byte field cannot hold a bigger number.
    for site in port.sites.iter().filter(|s| s.width == 1) {
        if let Some(v) = &found.values[site.want as usize] {
            if !(0..=127).contains(&(v.value as i64 + site.add as i64)) {
                why[site.want as usize] = Some("the new number does not fit");
            }
        }
    }
    let missing: Vec<usize> = (0..why.len()).filter(|&i| why[i].is_some()).collect();
    let describe = |i: &usize| (port.wants[*i].name.clone(), why[*i].unwrap_or(""));
    let core: Vec<_> = missing.iter().filter(|&&i| port.wants[i].core).map(describe).collect();
    if !core.is_empty() {
        return Err(Refused(core));
    }

    let mut out = client.to_vec();
    for site in &port.sites {
        let at = site.at as usize;
        match (&found.values[site.want as usize], why[site.want as usize]) {
            (Some(v), None) => {
                let value = v.value.wrapping_add_signed(site.add).to_le_bytes();
                out[at..at + site.width as usize].copy_from_slice(&value[..site.width as usize]);
            }
            _ => {
                if let Some((before, bytes)) = &site.without {
                    let from = at - *before as usize;
                    out[from..from + bytes.0.len()].copy_from_slice(&bytes.0);
                }
            }
        }
    }
    let off: BTreeSet<&String> = missing.iter().flat_map(|&i| &port.wants[i].modules).collect();
    for module in port.modules.iter().filter(|m| off.contains(&m.name)) {
        for (at, bytes) in &module.off {
            let at = *at as usize;
            out[at..at + bytes.0.len()].copy_from_slice(&bytes.0);
        }
    }
    let places = &port.version;
    // 1.26.71.1 -> 26 and 7
    let inside = found.file_version.map_or(version, |v| (v[1], v[2]));
    for (at, v) in [(places.major_at, inside.0), (places.tens_at, inside.1 / 10)] {
        out[at as usize..at as usize + 4].copy_from_slice(&v.to_le_bytes());
    }
    let shown = format!("{}.{}", version.0, version.1);
    for &at in places.texts.iter().filter(|_| shown.len() == places.shown.len()) {
        out[at as usize..at as usize + shown.len()].copy_from_slice(shown.as_bytes());
    }
    set_checksum(&mut out);
    let values = found.values.iter().zip(&port.wants).zip(&why).filter(|(_, w)| w.is_none()).filter_map(|((v, w), _)| Some((v.as_ref()?, w)));
    let (mut n, mut guessed, mut moved) = (0, 0, 0);
    for (v, w) in values {
        n += 1;
        guessed += v.guessed as usize;
        moved += (v.value != w.old) as usize;
    }
    Ok(Built {
        client: out,
        off: off.into_iter().cloned().collect(),
        missing: missing.iter().map(describe).collect(),
        found: n,
        guessed,
        moved,
    })
}

/// The program file's own checksum, the way Windows works it out.
pub fn set_checksum(d: &mut [u8]) {
    let pe = u32::from_le_bytes(d[0x3C..0x40].try_into().expect("4 bytes")) as usize;
    let at = pe + 24 + 64;
    d[at..at + 4].fill(0);
    let mut sum = 0u64;
    for c in d.chunks(2) {
        sum += c[0] as u64 | (*c.get(1).unwrap_or(&0) as u64) << 8;
        sum = (sum & 0xFFFF) + (sum >> 16);
    }
    let sum = (sum & 0xFFFF) as u32 + d.len() as u32;
    d[at..at + 4].copy_from_slice(&sum.to_le_bytes());
}
