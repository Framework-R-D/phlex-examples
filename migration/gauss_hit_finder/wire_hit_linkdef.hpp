#ifdef __CLING__
#pragma link C++ class geo::CryostatID + ;
#pragma link C++ class geo::TPCID + ;
#pragma link C++ class geo::PlaneID + ;
#pragma link C++ class geo::WireID + ;
#pragma link C++ class lar::range_t < unsigned long> + ;
#pragma link C++ class lar::sparse_vector < float> + ;
#pragma link C++ class lar::sparse_vector < float> ::datarange_t + ;
#pragma link C++ class std::vector < lar::sparse_vector < float> ::datarange_t> + ;
#pragma link C++ class recob::Wire + ;
#pragma link C++ class recob::Hit + ;
#pragma link C++ class std::vector < recob::Wire> + ;
#pragma link C++ class std::vector < recob::Hit> + ;
#endif
