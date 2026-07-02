# KneeTrack-IMU
KneeTrack IMU adalah sistem monitoring Range of Motion (ROM) sendi lutut secara real-time berbasis sensor IMU (Inertial Measurement Unit) yang terintegrasi pada side stabilizer knee brace. Sistem ini dirancang untuk membantu pasien rehabilitasi lutut memantau perkembangan ROM secara mandiri di rumah tanpa memerlukan kehadiran langsung tenaga medis.

Sistem mengklasifikasikan sudut lutut secara otomatis ke dalam empat kategori klinis:

| Status | Sudut Fleksi | Keterangan |
|--------|-------------|------------|
| 🔴 **Poor** | < 90° | Sangat terbatas — perlu evaluasi klinis |
| 🟡 **Fair** | 90° – 119° | Terbatas — tingkatkan intensitas latihan |
| 🟢 **Good** | 120° – 134° | Mendekati normal — lanjutkan program |
| 🟩 **Excellent** | ≥ 135° | Target rehabilitasi tercapai |
