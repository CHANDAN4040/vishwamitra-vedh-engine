import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Arrays;
import java.util.Map;

import com.kiranstudio.vishwamitravedh.VishwamitraVedh;
import com.kiranstudio.vishwamitravedh.VedhException;

public class Example {
    public static void main(String[] args) throws Exception {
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
        if (args.length > 1) checkParity(Path.of(args[0]), Path.of(args[1]));
        System.out.println(VishwamitraVedh.version() + " ok: sun " + sun[0] + ", asc " + cusps[0]);
    }

    private static void checkParity(Path pack, Path fixture) throws Exception {
        final double jd = 2451545;
        final int lahiri = VishwamitraVedh.LAHIRI;
        final double day = VishwamitraVedh.julday(2024, 4, 8, 0, VishwamitraVedh.GREGORIAN_CALENDAR)[0];
        final double[] span = VishwamitraVedh.panchangSpan(2460744.58, VishwamitraVedh.LIMB_TITHI, lahiri);
        final double[] after = VishwamitraVedh.panchangSpan(span[2], VishwamitraVedh.LIMB_TITHI, lahiri);
        if (span[2] != after[1]) throw new AssertionError("tithi endpoint");
        final double[] series = VishwamitraVedh.longitudeSeries(VishwamitraVedh.MOON, lahiri, jd, .25, 4);
        final double[] days = VishwamitraVedh.hinduDays(jd, 28.6139, 77.209, lahiri, 2);
        checkPadding(series, 400, 4);
        checkPadding(days, 372, 24);
        final int flags = VishwamitraVedh.FLG_TRUEPOS | VishwamitraVedh.FLG_ICRF
            | VishwamitraVedh.FLG_XYZ | VishwamitraVedh.FLG_SPEED;
        final double[] batch = VishwamitraVedh.positions(jd, lahiri, 1);
        final var results = Map.of(
            "mars_state", VishwamitraVedh.calc(jd, VishwamitraVedh.MARS, flags, VishwamitraVedh.TROPICAL),
            "tithi_boundary", new double[] {span[0], span[2], after[0], after[1]},
            "local_eclipse", VishwamitraVedh.nextEventAtSite(VishwamitraVedh.SOLAR_ECLIPSE,
                VishwamitraVedh.MOON, day, day + 1, 32.78306, -96.80667, 131, 0),
            "positions_batch", batch,
            "longitude_series", Arrays.copyOf(series, 4),
            "hindu_days", Arrays.copyOf(days, 24),
            // An OMM (JSON) through the text satellite API.
            "satellite_omm", Arrays.copyOf(VishwamitraVedh.satObserve("{\"EPOCH\":\"2008-09-20T12:25:40.104192\",\"MEAN_MOTION\":15.72125391,\"ECCENTRICITY\":0.0006703,\"INCLINATION\":51.6416,\"RA_OF_ASC_NODE\":247.4627,\"ARG_OF_PERICENTER\":130.536,\"MEAN_ANOMALY\":325.0288,\"BSTAR\":-1.1606e-05}",
                2454730.1, 28.6139, 77.209, 216, 1010, 10, 1), 12)
        );
        for (String row : Files.readAllLines(fixture)) {
            if (row.startsWith("#")) continue;
            final String[] fields = row.split("\t");
            final double[] values = results.get(fields[0]);
            if (values.length != fields.length - 2) throw new AssertionError(fields[0] + " length");
            final double tolerance = Double.parseDouble(fields[1]);
            for (int i = 0; i < values.length; i++) {
                final double error = Math.abs(values[i] - Double.parseDouble(fields[i + 2]));
                if (!(error <= tolerance)) throw new AssertionError(fields[0] + "[" + i + "]: " + error);
            }
        }
        VishwamitraVedh.loadDataBytes(Files.readAllBytes(pack));
        final byte[] empty = Arrays.copyOf("VVDATA01".getBytes(StandardCharsets.US_ASCII), 16);
        try { VishwamitraVedh.loadDataBytes(empty); throw new AssertionError("empty pack accepted"); }
        catch (VedhException expected) { }
        if (!Arrays.equals(VishwamitraVedh.positions(jd, lahiri, 1), batch))
            throw new AssertionError("failed replacement changed pack");
        VishwamitraVedh.unloadData();
        if (VishwamitraVedh.dataRange() != null) throw new AssertionError("pack still loaded");
        VishwamitraVedh.loadData(pack.toString());
        if (!Arrays.equals(VishwamitraVedh.positions(jd, lahiri, 1), batch))
            throw new AssertionError("file reload changed results");
    }

    private static void checkPadding(double[] values, int length, int used) {
        if (values.length != length) throw new AssertionError("batch length");
        for (int i = used; i < length; i++) {
            if (values[i] != 0) throw new AssertionError("batch padding at " + i);
        }
    }
}
