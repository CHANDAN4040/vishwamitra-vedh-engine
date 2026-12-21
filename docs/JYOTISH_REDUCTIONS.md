# Gandanta, Navamsa flags and Shodhya Pinda

`vv_gandanta` tests the Moon at a UT moment. It reports the Ganda Moola
nakshatra and its adjoining water–fire crossing even when the Moon is
outside the narrower Gandanta interval. The default uses the BPHS
two-ghatika window on either side of the actual crossing. An explicit
angular orb selects the degree-based convention.

`vv_navamsa_flags` uses the standard Parashara D9. It reports Vargottama
and Pushkara Navamsa separately from Pushkara Bhaga. Bhaga supports the
twelve-degree Jataka Parijata table and the four-element table. The
caller sets the degree tolerance for Bhaga.

`vv_shodhya_pinda` calculates one classical planet's Bhinnashtakavarga.
Trikona subtracts the smallest bindu in each element triplet. Ekadhipatya
then treats zero, unoccupied and occupied co-ruled signs according to
the BPHS 68 reduction. The multipliers use the twelve-sign and
seven-planet tables printed as Rāśiman and Grahman Chakras in the BPHS
69 translation. Occupancy and graha weights exclude the ascendant and
nodes. Use the separate Trikona and Ekadhipatya rows to trace the sums.

- [BPHS 67–69](https://lakshminarayanlenasia.com/articles/BPHS.pdf#page=221)
- [BPHS Gandanta time convention](https://parasara.net/learn/nakshatra-gandanta-three-borders-degrees-l92)
- [Jataka Parijata 1.58](https://astrofoxx.wordpress.com/wp-content/uploads/2018/11/jataka-parijata-vol-1.pdf#page=45)
- [Pushkara Navamsa divisions and elemental Bhaga](https://ashramsofindia.com/wp-content/uploads/2023/09/Predicting-Through-Navamsa-and-Nadi-Astrology-by-Sivam-Sundaram.pdf#page=44)
