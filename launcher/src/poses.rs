// Made by website_src/tools/make_poses.py - edit that, not this.
pub struct Drawing {
    pub name: &'static str,
    pub png: &'static [u8],
    /// where her blush is, in pixels: left, top, right, bottom
    pub blush: [usize; 4],
    /// the same eyes closed, and where they go: left, top, width, height
    pub blink: Option<(&'static [u8], [f32; 4])>,
}
pub const DRAWINGS: [Drawing; 10] = [
    Drawing {
        name: "paint",
        png: include_bytes!("../assets/poses/paint.png"),
        blush: [129, 70, 168, 91],
        blink: Some((include_bytes!("../assets/poses/paint_blink.png"), [115.0, 54.0, 54.0, 33.0])),
    },
    Drawing {
        name: "play",
        png: include_bytes!("../assets/poses/play.png"),
        blush: [141, 119, 206, 145],
        blink: Some((include_bytes!("../assets/poses/play_blink.png"), [122.0, 91.0, 92.0, 49.0])),
    },
    Drawing {
        name: "read",
        png: include_bytes!("../assets/poses/read.png"),
        blush: [282, 129, 348, 153],
        blink: Some((include_bytes!("../assets/poses/read_blink.png"), [266.0, 98.0, 95.0, 51.0])),
    },
    Drawing {
        name: "wrench",
        png: include_bytes!("../assets/poses/wrench.png"),
        blush: [142, 80, 180, 103],
        blink: Some((include_bytes!("../assets/poses/wrench_blink.png"), [126.0, 63.0, 59.0, 36.0])),
    },
    Drawing {
        name: "box",
        png: include_bytes!("../assets/poses/box.png"),
        blush: [190, 141, 269, 165],
        blink: None,
    },
    Drawing {
        name: "nap",
        png: include_bytes!("../assets/poses/nap.png"),
        blush: [206, 156, 221, 173],
        blink: None,
    },
    Drawing {
        name: "look",
        png: include_bytes!("../assets/poses/look.png"),
        blush: [108, 139, 177, 153],
        blink: Some((include_bytes!("../assets/poses/look_blink.png"), [100.0, 106.0, 96.0, 41.0])),
    },
    Drawing {
        name: "stand",
        png: include_bytes!("../assets/poses/stand.png"),
        blush: [224, 122, 287, 151],
        blink: Some((include_bytes!("../assets/poses/stand_blink.png"), [201.0, 92.0, 96.0, 57.0])),
    },
    Drawing {
        name: "leap",
        png: include_bytes!("../assets/poses/leap.png"),
        blush: [645, 154, 720, 174],
        blink: None,
    },
    Drawing {
        name: "lounge",
        png: include_bytes!("../assets/poses/lounge.png"),
        blush: [155, 169, 245, 206],
        blink: Some((include_bytes!("../assets/poses/lounge_blink.png"), [128.0, 131.0, 128.0, 68.0])),
    },
];
