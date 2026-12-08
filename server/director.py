from vaderSentiment.vaderSentiment import SentimentIntensityAnalyzer


class EmotionAI:
    def __init__(self) -> None:
        self.analyzer = SentimentIntensityAnalyzer()
        self.emotion_map = {
            "Happy": ["smile", "laugh", "joy", "happy", "glad", "sunshine"],
            "Sad": ["cry", "tears", "sad", "sorrow", "pain", "hurt", "die", "alone"],
            "Powerful": ["power", "strong", "survive", "win", "fight", "king", "alive", "unbreakable"],
            "Love": ["love", "heart", "kiss", "romance", "forever", "together"],
            "Angry": ["hate", "anger", "fury", "burn", "destroy", "rage"],
            "Fear": ["scared", "fear", "dark", "afraid", "run", "hide"],
            "Calm": ["hope", "light", "dream", "believe", "rise"],
        }

    def analyze(self, text: str) -> str:
        if not text or not text.strip():
            return "Calm"
        lower = text.lower()
        for emotion, keywords in self.emotion_map.items():
            if any(kw in lower for kw in keywords):
                return emotion

        compound = self.analyzer.polarity_scores(text)["compound"]
        if compound >= 0.45:
            return "Happy"
        if compound <= -0.45:
            return "Sad"
        if compound >= 0.15:
            return "Powerful"
        if compound <= -0.15:
            return "Angry"
        return "Calm"


class Director:
    """Selects animation, font size, and visual metadata for each lyric frame."""

    ANIMATION_BY_EMOTION = {
        "Happy": "slide_up",
        "Sad": "fade",
        "Powerful": "shake",
        "Love": "wave",
        "Angry": "glitch",
        "Fear": "glitch",
        "Calm": "typewriter",
    }

    def __init__(self) -> None:
        self.emotion_ai = EmotionAI()

    @staticmethod
    def determine_font(text: str) -> str:
        n = len(text)
        if n < 8:
            return "Large"
        if n < 18:
            return "Medium"
        return "Small"

    @staticmethod
    def detect_scene(progress_ms: int, duration_ms: int) -> str:
        if duration_ms <= 0:
            return "Verse"
        pct = progress_ms / duration_ms
        if pct < 0.1:
            return "Intro"
        if pct > 0.88:
            return "Outro"
        if 0.35 < pct < 0.65:
            return "Chorus"
        return "Verse"

    def compose_packet(self, current_lyric: dict, next_lyric: dict | None, track_info: dict) -> dict:
        text = current_lyric.get("text", "")
        emotion = self.emotion_ai.analyze(text)
        animation = self.ANIMATION_BY_EMOTION.get(emotion, "fade")
        scene = self.detect_scene(
            track_info.get("progress_ms", 0),
            track_info.get("duration_ms", 0),
        )

        duration = 5000
        if next_lyric and next_lyric.get("time", -1) != -1 and current_lyric.get("time", -1) >= 0:
            duration = max(800, int((next_lyric["time"] - current_lyric["time"]) * 1000))

        return {
            "type": "lyric",
            "time": current_lyric.get("time", -1),
            "lyric": text,
            "next": next_lyric.get("text", "") if next_lyric else "",
            "animation": animation,
            "emotion": emotion,
            "scene": scene,
            "font": self.determine_font(text),
            "shake": emotion in ("Powerful", "Angry"),
            "duration": duration,
            "title": track_info.get("name", ""),
            "artist": track_info.get("artist", ""),
            "is_playing": track_info.get("is_playing", False),
        }
