import com.kiranstudio.vishwamitravedh.VishwamitraVedh;
import com.kiranstudio.vishwamitravedh.VedhException;

public class Example {
    public static void main(String[] args) {
        VishwamitraVedh.loadData(args[0]);
        double[] jd = VishwamitraVedh.julday(2000, 1, 1, 12.0, VishwamitraVedh.GREGORIAN_CALENDAR);
        double[] sun = VishwamitraVedh.position(jd[0], VishwamitraVedh.SUN);
        if (Math.abs(sun[0] - 280.37) > 0.05) throw new AssertionError("sun " + sun[0]);
        double[] cusps = VishwamitraVedh.houses(jd[0], 28.6, 77.2, VishwamitraVedh.PLACIDUS, VishwamitraVedh.LAHIRI);
        if (cusps.length != 12) throw new AssertionError("cusps");
        if (VishwamitraVedh.nextStation(VishwamitraVedh.MERCURY, jd[0], jd[0] + 1) != null) throw new AssertionError("station");
        if (!"Ori".equals(VishwamitraVedh.constellationSymbol(
                (int) VishwamitraVedh.constellation(83.8, -5.4)[0]))) throw new AssertionError("constellation");
        try { VishwamitraVedh.position(1e6, VishwamitraVedh.MARS); throw new AssertionError("no error"); }
        catch (VedhException expected) { }
        double[] moon = VishwamitraVedh.calc(jd[0], VishwamitraVedh.MOON, VishwamitraVedh.FLG_SPEED, VishwamitraVedh.TROPICAL);
        if (moon[3] < 11 || moon[3] > 16) throw new AssertionError("moon speed " + moon[3]);
        double[] utc = VishwamitraVedh.utcToJd(2016, 12, 31, 23, 59, 60.5, VishwamitraVedh.GREGORIAN_CALENDAR);
        if (Math.abs(utc[0] - 2457754.500795) > 1e-6) throw new AssertionError("utc " + utc[0]);
        double[] lunar = VishwamitraVedh.eclipseAttributes(VishwamitraVedh.LUNAR_ECLIPSE, 2458327.35, Double.NaN, Double.NaN);
        if (lunar[5] != 129) throw new AssertionError("saros " + lunar[5]);
        System.out.println(VishwamitraVedh.version() + " ok: sun " + sun[0] + ", asc " + cusps[0]);
    }
}
