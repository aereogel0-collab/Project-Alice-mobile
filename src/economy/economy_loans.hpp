#pragma once
// Loans between nations (vanilla-style), written against the data container only so it can be tested on its own.
//
// A nation's whole debt stays in nation.local_loan (all older code keeps using that). The parts held by foreign
// national banks are recorded in unilateral_relationship(target = creditor, source = debtor).owns_debt_of; whatever
// local_loan has beyond those records is owed to the nation's own national bank, which has no record.
//
// A bank's money (nation.national_bank) counts the money it lent too: what it can still lend is its deposits minus
// everything it lent (abroad, and to its own government). Interest is paid into the creditors' banks; a default
// costs foreign creditors what they were owed.

#include <vector>
#include <algorithm>
#include "dcon_generated.hpp"

namespace economy::loans {

constexpr float min_record = 0.01f;   // smaller loan records are cleared
constexpr int32_t max_lenders = 5;    // a new loan is split over at most this many banks (largest first)

inline bool nation_exists(dcon::data_container const& w, dcon::nation_id n) {
	return bool(n) && w.nation_is_valid(n) && w.nation_get_owned_province_count(n) > 0;
}

// cached sums over all loan records: what each nation owes abroad, and what its bank lent abroad
struct totals {
	std::vector<float> owed_abroad;
	std::vector<float> lent_abroad;
};

inline totals compute_totals(dcon::data_container& w) {
	totals t;
	t.owed_abroad.assign(w.nation_size(), 0.0f);
	t.lent_abroad.assign(w.nation_size(), 0.0f);
	w.for_each_unilateral_relationship([&](dcon::unilateral_relationship_id rel) {
		auto amount = w.unilateral_relationship_get_owns_debt_of(rel);
		if(!(amount > 0.0f))
			return;
		auto creditor = w.unilateral_relationship_get_target(rel);
		auto debtor = w.unilateral_relationship_get_source(rel);
		if(!creditor || !debtor || creditor == debtor)
			return;
		t.owed_abroad[debtor.index()] += amount;
		t.lent_abroad[creditor.index()] += amount;
	});
	return t;
}

inline void set_record(dcon::data_container& w, dcon::unilateral_relationship_id rel, float amount, totals& t) {
	auto creditor = w.unilateral_relationship_get_target(rel);
	auto debtor = w.unilateral_relationship_get_source(rel);
	auto old_amount = std::max(0.0f, w.unilateral_relationship_get_owns_debt_of(rel));
	if(!(amount >= min_record))
		amount = 0.0f;
	w.unilateral_relationship_set_owns_debt_of(rel, amount);
	if(creditor && debtor && creditor != debtor) {
		t.owed_abroad[debtor.index()] += amount - old_amount;
		t.lent_abroad[creditor.index()] += amount - old_amount;
	}
}

inline void add_record(dcon::data_container& w, dcon::nation_id creditor, dcon::nation_id debtor, float amount, totals& t) {
	auto rel = w.get_unilateral_relationship_by_unilateral_pair(creditor, debtor);
	if(!rel)
		rel = w.force_create_unilateral_relationship(creditor, debtor);
	set_record(w, rel, w.unilateral_relationship_get_owns_debt_of(rel) + amount, t);
}

// the part of a nation's debt held by its own national bank
inline float own_bank_part(dcon::data_container const& w, dcon::nation_id n, totals const& t) {
	return std::max(0.0f, w.nation_get_local_loan(n) - t.owed_abroad[n.index()]);
}

// money a nation's bank can still lend
inline float available_to_lend(dcon::data_container const& w, dcon::nation_id n, totals const& t) {
	return w.nation_get_national_bank(n) - t.lent_abroad[n.index()] - own_bank_part(w, n, t);
}

// new debt is borrowed from the largest banks with money to spare that are not at war with the debtor (vanilla);
// what they can't cover comes from the debtor's own bank
template<typename AtWar>
void borrow(dcon::data_container& w, dcon::nation_id debtor, float need, totals& t, AtWar&& at_war) {
	struct lender {
		dcon::nation_id n;
		float available;
	};
	std::vector<lender> lenders;
	for(auto c : w.in_nation) {
		if(c.id == debtor || !nation_exists(w, c.id) || at_war(c.id, debtor))
			continue;
		auto available = available_to_lend(w, c.id, t);
		if(available >= 1.0f)
			lenders.push_back(lender{ c.id, available });
	}
	std::sort(lenders.begin(), lenders.end(), [](lender const& a, lender const& b) {
		if(a.available != b.available)
			return a.available > b.available;
		return a.n.index() < b.n.index();
	});
	int32_t used = 0;
	for(auto const& l : lenders) {
		if(need < min_record || used >= max_lenders)
			break;
		auto take = std::min(need, l.available);
		add_record(w, l.n, debtor, take, t);
		need -= take;
		++used;
	}
}

inline void scale_records(dcon::data_container& w, dcon::nation_id debtor, float ratio, totals& t) {
	ratio = std::clamp(ratio, 0.0f, 1.0f);
	for(auto rel : w.nation_get_unilateral_relationship_as_source(debtor)) {
		auto amount = rel.get_owns_debt_of();
		if(amount > 0.0f)
			set_record(w, rel.id, amount * ratio, t);
	}
}

// brings one nation's records in line after its debt changed from previous_debt to its current local_loan
template<typename AtWar>
void settle(dcon::data_container& w, dcon::nation_id debtor, float previous_debt, totals& t, AtWar&& at_war) {
	auto const debt = std::max(0.0f, w.nation_get_local_loan(debtor));
	auto const abroad = t.owed_abroad[debtor.index()];
	if(debt < min_record) {
		if(abroad > 0.0f)
			scale_records(w, debtor, 0.0f, t);
		return;
	}
	if(debt > previous_debt + min_record) {
		borrow(w, debtor, debt - std::max(previous_debt, abroad), t, at_war);
	} else if(debt < previous_debt - min_record && previous_debt > 0.0f) {
		// repayment: every creditor gets back the same share
		scale_records(w, debtor, debt / previous_debt, t);
	}
	// records can never claim more than the whole debt
	auto const now_abroad = t.owed_abroad[debtor.index()];
	if(now_abroad > debt && now_abroad > 0.0f)
		scale_records(w, debtor, debt / now_abroad, t);
}

// daily: drop loans of nations that no longer exist, pay each creditor its share of the interest (charged on the
// debt as it stood at the start of the day), and settle every nation whose debt changed today
template<typename AtWar>
void settle_daily(dcon::data_container& w, std::vector<float> const& previous_debt, std::vector<float> const& interest_paid, AtWar&& at_war) {
	auto t = compute_totals(w);

	w.for_each_unilateral_relationship([&](dcon::unilateral_relationship_id rel) {
		auto amount = w.unilateral_relationship_get_owns_debt_of(rel);
		if(!(amount > 0.0f))
			return;
		auto creditor = w.unilateral_relationship_get_target(rel);
		auto debtor = w.unilateral_relationship_get_source(rel);
		if(creditor == debtor || !nation_exists(w, debtor) || !nation_exists(w, creditor)) {
			if(creditor != debtor && nation_exists(w, creditor)) // the debtor is gone: the creditor loses the money
				w.nation_set_national_bank(creditor, std::max(0.0f, w.nation_get_national_bank(creditor) - amount));
			set_record(w, rel, 0.0f, t);
		}
	});

	for(auto n : w.in_nation) {
		auto const i = size_t(n.id.index());
		auto const before = i < previous_debt.size() ? previous_debt[i] : 0.0f;
		auto const interest = i < interest_paid.size() ? interest_paid[i] : 0.0f;
		if(interest > 0.0f && before > 0.0f) {
			float paid_abroad = 0.0f;
			for(auto rel : n.get_unilateral_relationship_as_source()) {
				auto amount = rel.get_owns_debt_of();
				auto creditor = rel.get_target();
				if(amount > 0.0f && creditor != n) {
					auto share = interest * std::min(1.0f, amount / before);
					creditor.set_national_bank(creditor.get_national_bank() + share);
					paid_abroad += share;
				}
			}
			n.set_national_bank(n.get_national_bank() + std::max(0.0f, interest - paid_abroad));
		}
		if(nation_exists(w, n.id) || t.owed_abroad[i] > 0.0f)
			settle(w, n.id, before, t, at_war);
	}
}

// a default: foreign creditors lose what they were owed; returns them (for the vanilla default events)
inline std::vector<dcon::nation_id> default_on_loans(dcon::data_container& w, dcon::nation_id debtor) {
	std::vector<dcon::nation_id> creditors;
	for(auto rel : w.nation_get_unilateral_relationship_as_source(debtor)) {
		auto amount = rel.get_owns_debt_of();
		auto creditor = rel.get_target();
		if(amount > 0.0f && creditor && creditor != debtor) {
			creditor.set_national_bank(std::max(0.0f, creditor.get_national_bank() - amount));
			creditors.push_back(creditor.id);
		}
		if(amount != 0.0f)
			rel.set_owns_debt_of(0.0f);
	}
	return creditors;
}

inline float foreign_debt_of(dcon::data_container const& w, dcon::nation_id debtor) {
	float total = 0.0f;
	for(auto rel : w.nation_get_unilateral_relationship_as_source(debtor)) {
		if(rel.get_target() != debtor)
			total += std::max(0.0f, rel.get_owns_debt_of());
	}
	return total;
}
inline float owed_to(dcon::data_container const& w, dcon::nation_id creditor, dcon::nation_id debtor) {
	if(creditor == debtor)
		return std::max(0.0f, w.nation_get_local_loan(debtor) - foreign_debt_of(w, debtor));
	auto rel = w.get_unilateral_relationship_by_unilateral_pair(creditor, debtor);
	return rel ? std::max(0.0f, w.unilateral_relationship_get_owns_debt_of(rel)) : 0.0f;
}
inline float lent_out(dcon::data_container const& w, dcon::nation_id creditor) {
	float total = 0.0f;
	for(auto rel : w.nation_get_unilateral_relationship_as_target(creditor)) {
		if(rel.get_source() != creditor)
			total += std::max(0.0f, rel.get_owns_debt_of());
	}
	return total;
}

} // namespace economy::loans
